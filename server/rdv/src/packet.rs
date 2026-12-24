//! One PRUDP packet (`PacketOut::Pack`, `PacketIn::Unpack`):
//!
//! | bytes | |
//! |---|---|
//! | 1, 1 | source and destination: stream type << 4, port |
//! | 1 | kind (3 bits) and flags |
//! | 1 | the sender's session |
//! | 4 | signature: what the receiver gave the sender when they connected |
//! | 2 | sequence number |
//! | 4 | `Syn`, `Connect`: the signature that the receiver is to use |
//! | 1 | `Data`: number of the fragment, 0 for the last |
//! | 2 | with `HAS_SIZE`: size of the payload, so another packet can follow |
//! | n | payload, compressed and then encrypted |
//! | 4 | checksum of all before it |

use crate::cipher;

pub const ACK: u8 = 0x08;
pub const RELIABLE: u8 = 0x10;
pub const NEED_ACK: u8 = 0x20;
pub const HAS_SIZE: u8 = 0x40;

/// The stream type of RendezVous, the only one that is served.
pub const RENDEZVOUS: u8 = 3;

/// The most one payload may hold after expansion. The client sends at most 963 bytes in a packet.
pub const MAX_PAYLOAD: usize = 4096;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Kind {
    Syn,
    Connect,
    Data,
    Disconnect,
    Ping,
    User,
}

impl Kind {
    fn from_bits(bits: u8) -> Option<Kind> {
        [Kind::Syn, Kind::Connect, Kind::Data, Kind::Disconnect, Kind::Ping, Kind::User].get(bits as usize & 7).copied()
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Packet {
    pub source: u8,
    pub destination: u8,
    pub kind: Kind,
    pub flags: u8,
    pub session: u8,
    pub signature: u32,
    pub sequence: u16,
    pub connection_signature: u32,
    pub fragment: u8,
    pub payload: Vec<u8>,
}

impl Packet {
    /// A packet without a payload that answers `to`, from its destination to its source.
    pub fn reply(to: &Packet, flags: u8) -> Packet {
        Packet {
            source: to.destination,
            destination: to.source,
            kind: to.kind,
            flags,
            session: 0,
            signature: 0,
            sequence: to.sequence,
            connection_signature: 0,
            fragment: to.fragment,
            payload: Vec::new(),
        }
    }

    pub fn has(&self, flag: u8) -> bool {
        self.flags & flag != 0
    }

    pub fn encode(&self, seed: u32) -> Vec<u8> {
        let mut out = Vec::with_capacity(self.payload.len() + 24);
        let sized = self.kind == Kind::Data;
        let flags = self.flags & !HAS_SIZE | if sized { HAS_SIZE } else { 0 };
        out.extend([self.source, self.destination, self.kind as u8 | flags & !7, self.session]);
        out.extend(self.signature.to_le_bytes());
        out.extend(self.sequence.to_le_bytes());
        match self.kind {
            Kind::Syn | Kind::Connect => out.extend(self.connection_signature.to_le_bytes()),
            Kind::Data => out.push(self.fragment),
            _ => {}
        }
        let mut payload = Vec::new();
        if !self.payload.is_empty() {
            payload = cipher::store(&self.payload);
            cipher::rc4(&mut payload);
        }
        if sized {
            out.extend((payload.len() as u16).to_le_bytes());
        }
        out.extend(payload);
        let sum = cipher::checksum(&out, seed);
        out.extend(sum.to_le_bytes());
        out
    }

    /// The packet at the start of `data`, and how many bytes it took. `None` for anything that isn't one.
    pub fn decode(data: &[u8], seed: u32) -> Option<(Packet, usize)> {
        let mut at = 0usize;
        let mut take = |n: usize| {
            let part = data.get(at..at.checked_add(n)?)?;
            at += n;
            Some(part)
        };
        let head = take(4)?;
        let (source, destination, bits, session) = (head[0], head[1], head[2], head[3]);
        let kind = Kind::from_bits(bits)?;
        let signature = u32::from_le_bytes(take(4)?.try_into().ok()?);
        let sequence = u16::from_le_bytes(take(2)?.try_into().ok()?);
        let mut connection_signature = 0;
        let mut fragment = 0;
        match kind {
            Kind::Syn | Kind::Connect => connection_signature = u32::from_le_bytes(take(4)?.try_into().ok()?),
            Kind::Data => fragment = take(1)?[0],
            _ => {}
        }
        let size = if bits & HAS_SIZE != 0 {
            u16::from_le_bytes(take(2)?.try_into().ok()?) as usize
        } else {
            0
        };
        let start = at;
        let end = if bits & HAS_SIZE != 0 { start + size } else { data.len().checked_sub(4)? };
        let raw = data.get(start..end)?;
        let sum = u32::from_le_bytes(data.get(end..end + 4)?.try_into().ok()?);
        if cipher::checksum(&data[..end], seed) != sum {
            return None;
        }
        let mut payload = Vec::new();
        if !raw.is_empty() {
            let mut plain = raw.to_vec();
            cipher::rc4(&mut plain);
            payload = cipher::expand(&plain, MAX_PAYLOAD)?;
        }
        let packet = Packet {
            source, destination, kind, flags: bits & !7, session, signature, sequence, connection_signature, fragment,
            payload,
        };
        Some((packet, end + 4))
    }

    /// Every packet of a datagram, up to the first that isn't valid.
    pub fn decode_all(mut data: &[u8], seed: u32) -> Vec<Packet> {
        let mut out = Vec::new();
        while let Some((packet, used)) = Packet::decode(data, seed) {
            out.push(packet);
            data = &data[used..];
        }
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn data(fragment: u8, payload: &[u8]) -> Packet {
        Packet {
            source: 0x31, destination: 0x3f, kind: Kind::Data, flags: RELIABLE | NEED_ACK | HAS_SIZE, session: 7,
            signature: 0x1234_5678, sequence: 9, connection_signature: 0, fragment, payload: payload.to_vec(),
        }
    }

    #[test]
    fn round_trip_of_bundled_packets() {
        let (a, b) = (data(1, b"first"), data(0, b"second"));
        let datagram = [a.encode(5), b.encode(5)].concat();
        assert_eq!(Packet::decode_all(&datagram, 5), [a, b]);
        assert!(Packet::decode_all(&datagram, 6).is_empty(), "another access key");
    }

    #[test]
    fn a_connection_request_from_the_original() {
        let bytes = [0x3f, 0x31, 0x20, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xb3, 0x96, 0x93, 0x74];
        let (packet, used) = Packet::decode(&bytes, cipher::seed("test")).unwrap();
        assert_eq!((packet.kind, packet.source, packet.destination, used), (Kind::Syn, 0x3f, 0x31, 18));
        assert_eq!(packet.encode(cipher::seed("test")), bytes);
    }
}
