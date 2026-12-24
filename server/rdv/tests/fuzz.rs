//! Bytes nobody should send, to everything that reads bytes. The numbers are the same at every run.

use rdv::call::{request, Request};
use rdv::cipher;
use rdv::endpoint::{Endpoint, MAX_MESSAGE};
use rdv::packet::{Kind, Packet, MAX_PAYLOAD, NEED_ACK, RELIABLE};
use rdv::wire::Reader;
use std::time::{Duration, Instant};

struct Random(u64);

impl Random {
    fn next(&mut self, below: usize) -> usize {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        (self.0 >> 16) as usize % below
    }

    fn bytes(&mut self, longest: usize) -> Vec<u8> {
        (0..self.next(longest + 1)).map(|_| self.next(256) as u8).collect()
    }

    /// `data` with a few bytes changed, cut, repeated, or replaced by a number that is likely to be a limit.
    fn change(&mut self, data: &[u8]) -> Vec<u8> {
        let mut out = data.to_vec();
        for _ in 0..=self.next(3) {
            if out.is_empty() {
                break;
            }
            let at = self.next(out.len());
            match self.next(4) {
                0 => out[at] = self.next(256) as u8,
                1 => out.truncate(at),
                2 => out.extend_from_within(at..),
                _ => {
                    let n = [0u32, 1, 0x7FFF, 0xFFFF, 0x1_0000, 0x7FFF_FFFF, u32::MAX][self.next(7)].to_le_bytes();
                    for (to, from) in out[at..].iter_mut().zip(n) {
                        *to = from;
                    }
                }
            }
        }
        out
    }
}

fn data(sequence: u16, fragment: u8, payload: Vec<u8>) -> Packet {
    Packet {
        source: 0x3f, destination: 0x31, kind: Kind::Data, flags: RELIABLE | NEED_ACK, session: 5, signature: 77, sequence,
        connection_signature: 88, fragment, payload,
    }
}

#[test]
fn packets() {
    let mut r = Random(1);
    let good = [data(2, 0, b"hello".to_vec()).encode(9), data(3, 1, vec![7; 900]).encode(9)].concat();
    let mut accepted = 0;
    for i in 0..60_000 {
        let mut bytes = if i % 3 == 0 { r.bytes(200) } else { r.change(&good) };
        if i % 2 == 0 && bytes.len() >= 4 {
            // a right checksum, so that what is behind it is reached
            let end = bytes.len() - 4;
            if bytes.len() > 2 {
                bytes[2] &= !0x40;
            }
            let sum = cipher::checksum(&bytes[..end], 9);
            bytes[end..].copy_from_slice(&sum.to_le_bytes());
        }
        for p in Packet::decode_all(&bytes, 9) {
            accepted += 1;
            assert!(p.payload.len() <= MAX_PAYLOAD);
        }
    }
    assert!(accepted > 1000, "only {accepted} got through: the test tests too little");
}

#[test]
fn expansion_is_limited() {
    let bomb = miniz_oxide::deflate::compress_to_vec_zlib(&vec![0; 1 << 20], 9);
    for ratio in [1, 2, 255] {
        assert_eq!(cipher::expand(&[&[ratio], &bomb[..]].concat(), MAX_PAYLOAD), None);
    }
    let mut r = Random(2);
    for _ in 0..20_000 {
        let bytes = r.change(&[&[4], &bomb[..64]].concat());
        assert!(cipher::expand(&bytes, MAX_PAYLOAD).is_none_or(|v| v.len() <= MAX_PAYLOAD));
    }
}

#[test]
fn requests() {
    let mut r = Random(3);
    let good = request("GameSessionProtocol", "GameSessionProtocol::CreateSession_V1", 7, &["GameSession"], &[1; 40]);
    for i in 0..60_000 {
        let mut bytes = if i % 4 == 0 { r.bytes(100) } else { r.change(&good) };
        if i % 2 == 0 && bytes.len() >= 4 {
            let size = bytes.len() as u32 - 4;
            bytes[..4].copy_from_slice(&size.to_le_bytes());
        }
        if let Ok(mut request) = Request::parse(&bytes) {
            let _ = request.arguments.list(8, 1, |r| r.variant());
            let _ = request.arguments.string();
        }
        let _ = Reader::new(&bytes).list(usize::MAX, 0, |r| r.uuid());
    }
}

#[test]
fn a_connection() {
    let mut r = Random(4);
    let start = Instant::now();
    for _ in 0..200 {
        let mut e = Endpoint::accept(&data(1, 0, vec![]), 9, start);
        let mut now = start;
        for _ in 0..400 {
            let (mut messages, mut out) = (vec![], vec![]);
            let payload = r.bytes(MAX_PAYLOAD);
            let mut p = data(r.next(100) as u16, r.next(3) as u8, payload);
            p.flags = (r.next(32) << 3) as u8;
            p.kind = [Kind::Data, Kind::Data, Kind::Data, Kind::Ping, Kind::User, Kind::Syn, Kind::Connect][r.next(7)];
            e.receive(p, now, &mut messages, &mut out);
            assert!(messages.iter().all(|m| m.len() <= MAX_MESSAGE));
            for m in &messages {
                e.send(m, now, &mut out);
            }
            now += Duration::from_millis(r.next(50) as u64);
            e.tick(now, &mut out);
            assert!(out.len() < 1100, "{} packets for one", out.len());
        }
    }
}
