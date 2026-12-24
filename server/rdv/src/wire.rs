//! The basic types (`_Type_*`, `ByteStream`): little endian, strings with a 16-bit size that counts their final zero.

use std::fmt;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub struct Malformed;

impl fmt::Display for Malformed {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        f.write_str("malformed data")
    }
}

impl std::error::Error for Malformed {}

pub type Result<T> = std::result::Result<T, Malformed>;

/// `qUUID`, in the order of its 16 bytes on the wire.
#[derive(Clone, Copy, Debug, Default, PartialEq, Eq, Hash, PartialOrd, Ord)]
pub struct Uuid(pub [u8; 16]);

#[derive(Clone, Copy, Debug, Default, PartialEq, Eq)]
pub struct Property {
    pub id: u32,
    pub value: u32,
}

/// `Variant`, by its type byte 0 to 7.
#[derive(Clone, Debug, PartialEq)]
pub enum Variant {
    None,
    Int(i64),
    Double(f64),
    Bool(bool),
    Text(String),
    Date(u64),
    Unsigned(u64),
    Uuid(Uuid),
}

pub struct Reader<'a> {
    data: &'a [u8],
}

impl<'a> Reader<'a> {
    pub fn new(data: &'a [u8]) -> Self {
        Reader { data }
    }

    pub fn left(&self) -> usize {
        self.data.len()
    }

    pub fn bytes(&mut self, n: usize) -> Result<&'a [u8]> {
        if n > self.data.len() {
            return Err(Malformed);
        }
        let (part, rest) = self.data.split_at(n);
        self.data = rest;
        Ok(part)
    }

    fn array<const N: usize>(&mut self) -> Result<[u8; N]> {
        self.bytes(N)?.try_into().map_err(|_| Malformed)
    }

    pub fn u8(&mut self) -> Result<u8> {
        Ok(self.array::<1>()?[0])
    }

    pub fn u16(&mut self) -> Result<u16> {
        Ok(u16::from_le_bytes(self.array()?))
    }

    pub fn u32(&mut self) -> Result<u32> {
        Ok(u32::from_le_bytes(self.array()?))
    }

    pub fn u64(&mut self) -> Result<u64> {
        Ok(u64::from_le_bytes(self.array()?))
    }

    pub fn uuid(&mut self) -> Result<Uuid> {
        Ok(Uuid(self.array()?))
    }

    pub fn string(&mut self) -> Result<String> {
        let size = self.u16()? as usize;
        if size == 0 {
            return Ok(String::new());
        }
        let text = self.bytes(size)?.strip_suffix(&[0]).ok_or(Malformed)?;
        if text.contains(&0) {
            return Err(Malformed);
        }
        String::from_utf8(text.to_vec()).map_err(|_| Malformed)
    }

    /// A list of at most `limit` items, each of which takes at least `least` bytes.
    pub fn list<T>(&mut self, limit: usize, least: usize, item: impl Fn(&mut Self) -> Result<T>) -> Result<Vec<T>> {
        let n = self.u32()? as usize;
        if n > limit || n * least > self.left() {
            return Err(Malformed);
        }
        (0..n).map(|_| item(self)).collect()
    }

    pub fn property(&mut self) -> Result<Property> {
        Ok(Property { id: self.u32()?, value: self.u32()? })
    }

    pub fn variant(&mut self) -> Result<Variant> {
        Ok(match self.u8()? {
            0 => Variant::None,
            1 => Variant::Int(self.u64()? as i64),
            2 => Variant::Double(f64::from_bits(self.u64()?)),
            3 => Variant::Bool(self.u8()? != 0),
            4 => Variant::Text(self.string()?),
            5 => Variant::Date(self.u64()?),
            6 => Variant::Unsigned(self.u64()?),
            7 => Variant::Uuid(self.uuid()?),
            _ => return Err(Malformed),
        })
    }
}

#[derive(Clone, Default)]
pub struct Writer {
    data: Vec<u8>,
}

impl Writer {
    pub fn new() -> Self {
        Self::default()
    }

    pub fn finish(self) -> Vec<u8> {
        self.data
    }

    pub fn bytes(&mut self, data: &[u8]) -> &mut Self {
        self.data.extend_from_slice(data);
        self
    }

    pub fn u8(&mut self, v: u8) -> &mut Self {
        self.bytes(&[v])
    }

    pub fn u16(&mut self, v: u16) -> &mut Self {
        self.bytes(&v.to_le_bytes())
    }

    pub fn u32(&mut self, v: u32) -> &mut Self {
        self.bytes(&v.to_le_bytes())
    }

    pub fn u64(&mut self, v: u64) -> &mut Self {
        self.bytes(&v.to_le_bytes())
    }

    pub fn uuid(&mut self, v: &Uuid) -> &mut Self {
        self.bytes(&v.0)
    }

    /// A string, cut before the first zero in it and at what the 16-bit size can say.
    pub fn string(&mut self, v: &str) -> &mut Self {
        let v = v.split('\0').next().unwrap_or("");
        let mut end = v.len().min(0xFFFE);
        while !v.is_char_boundary(end) {
            end -= 1;
        }
        self.u16(end as u16 + 1).bytes(&v.as_bytes()[..end]).u8(0)
    }

    pub fn list<T>(&mut self, items: &[T], mut item: impl FnMut(&mut Self, &T)) -> &mut Self {
        self.u32(items.len() as u32);
        items.iter().for_each(|i| item(self, i));
        self
    }

    pub fn property(&mut self, v: &Property) -> &mut Self {
        self.u32(v.id).u32(v.value)
    }

    pub fn variant(&mut self, v: &Variant) -> &mut Self {
        match v {
            Variant::None => self.u8(0),
            Variant::Int(x) => self.u8(1).u64(*x as u64),
            Variant::Double(x) => self.u8(2).u64(x.to_bits()),
            Variant::Bool(x) => self.u8(3).u8(*x as u8),
            Variant::Text(x) => self.u8(4).string(x),
            Variant::Date(x) => self.u8(5).u64(*x),
            Variant::Unsigned(x) => self.u8(6).u64(*x),
            Variant::Uuid(x) => self.u8(7).uuid(x),
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn strings() {
        let mut w = Writer::new();
        w.string("Ajay").string("").string("a\0b");
        let data = w.finish();
        assert_eq!(&data[..7], b"\x05\0Ajay\0");
        let mut r = Reader::new(&data);
        assert_eq!((r.string().unwrap(), r.string().unwrap(), r.string().unwrap()), ("Ajay".into(), "".into(), "a".into()));
        assert_eq!(Reader::new(b"\x03\0abc").string(), Err(Malformed), "no final zero");
        assert_eq!(Reader::new(b"\xff\xffabc").string(), Err(Malformed), "longer than the data");
    }

    #[test]
    fn a_list_cannot_claim_more_than_is_there() {
        let mut data = u32::MAX.to_le_bytes().to_vec();
        data.extend([0; 8]);
        assert_eq!(Reader::new(&data).list(usize::MAX, 8, |r| r.property()), Err(Malformed));
        data[..4].copy_from_slice(&1u32.to_le_bytes());
        assert_eq!(Reader::new(&data).list(10, 8, |r| r.property()).unwrap().len(), 1);
    }

    #[test]
    fn variants() {
        let all = [Variant::None, Variant::Int(-3), Variant::Double(1.5), Variant::Bool(true), Variant::Text("x".into()),
                   Variant::Date(9), Variant::Unsigned(u64::MAX), Variant::Uuid(Uuid([7; 16]))];
        let mut w = Writer::new();
        all.iter().for_each(|v| { w.variant(v); });
        let data = w.finish();
        let mut r = Reader::new(&data);
        all.iter().for_each(|v| assert_eq!(r.variant().unwrap(), *v));
        assert_eq!(r.left(), 0);
    }
}
