//! A call to a service and its answer (`ClientProtocol`, `Protocol::AddCallResponse`). Services and methods go by name:
//!
//! request: size (32 bits), protocol, 1 (8 bits), number of the call, method, versions of the classes used, arguments
//! answer: size, protocol, 0, 1 (8 bits), number of the call, method with a `*`, results
//! failure: size, protocol, 0, 0 (8 bits), result code, number of the call

use crate::wire::{Malformed, Reader, Result, Writer};

/// Results of the library, as the client's `SystemError` knows them.
pub mod result {
    pub const SUCCESS: u32 = 0x0001_0001;
    pub const NOT_IMPLEMENTED: u32 = 0x8001_0002;
    pub const INVALID_ARGUMENT: u32 = 0x8001_000A;
    pub const ACCESS_DENIED: u32 = 0x8001_0006;
    pub const INVALID_CREDENTIALS: u32 = 0x8003_0065;
}

pub struct Request<'a> {
    pub protocol: String,
    pub method: String,
    pub id: u32,
    pub arguments: Reader<'a>,
}

impl<'a> Request<'a> {
    /// `message` is one whole message, its size included.
    pub fn parse(message: &'a [u8]) -> Result<Request<'a>> {
        let mut r = Reader::new(message);
        if r.u32()? as usize != r.left() {
            return Err(Malformed);
        }
        let protocol = r.string()?;
        if r.u8()? != 1 {
            return Err(Malformed);
        }
        let id = r.u32()?;
        let method = r.string()?;
        // ClassVersionContainer: every class is version 1 in this game
        for (_, version) in r.list(32, 5, |r| Ok((r.string()?, r.u16()?)))? {
            if version != 1 {
                return Err(Malformed);
            }
        }
        Ok(Request { protocol, method, id, arguments: r })
    }
}

fn message(body: impl FnOnce(&mut Writer)) -> Vec<u8> {
    let mut w = Writer::new();
    body(&mut w);
    let body = w.finish();
    let mut out = (body.len() as u32).to_le_bytes().to_vec();
    out.extend(body);
    out
}

pub fn success(protocol: &str, method: &str, id: u32, results: &[u8]) -> Vec<u8> {
    message(|w| {
        w.string(protocol).u8(0).u8(1).u32(id).string(&format!("{method}*")).bytes(results);
    })
}

pub fn failure(protocol: &str, id: u32, code: u32) -> Vec<u8> {
    message(|w| {
        w.string(protocol).u8(0).u8(0).u32(code).u32(id);
    })
}

/// The result code of an answer made by [`success`] or [`failure`].
pub fn result_of(answer: &[u8]) -> Result<u32> {
    let mut r = Reader::new(answer);
    r.u32()?;
    r.string()?;
    r.u8()?;
    if r.u8()? == 0 { r.u32() } else { Ok(result::SUCCESS) }
}

/// Whether it is an answer, to a call that the server made.
pub fn is_answer(message: &[u8]) -> bool {
    let mut r = Reader::new(message);
    r.u32().is_ok_and(|size| size as usize == r.left()) && r.string().is_ok() && r.u8() == Ok(0)
}

/// A call, as either side makes it.
pub fn request(protocol: &str, method: &str, id: u32, classes: &[&str], arguments: &[u8]) -> Vec<u8> {
    message(|w| {
        w.string(protocol).u8(1).u32(id).string(method);
        w.list(classes, |w, c| {
            w.string(c).u16(1);
        });
        w.bytes(arguments);
    })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn round_trip() {
        let m = request("NewsProtocol", "NewsProtocol::GetChannels_V1", 7, &["ResultRange"], &[1, 2, 3]);
        let r = Request::parse(&m).unwrap();
        assert_eq!((r.protocol.as_str(), r.id, r.arguments.left()), ("NewsProtocol", 7, 3));
        assert!(Request::parse(&m[..m.len() - 1]).is_err());
        let answer = success("P", "P::M_V1", 1, &[]);
        assert!(Request::parse(&answer).is_err(), "an answer is not a request");
        assert_eq!([&answer, &failure("P", 1, 2), &m].map(|m| is_answer(m)), [true, true, false]);
    }
}
