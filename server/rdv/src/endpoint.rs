//! The server's end of a connection: `PRUDPEndPoint` as seen from the other side. It has no socket and no clock of its
//! own; the caller passes both in.

use crate::packet::{Kind, Packet, ACK, NEED_ACK, RELIABLE};
use std::collections::{BTreeMap, VecDeque};
use std::time::{Duration, Instant};

/// The client receives at most 1000 bytes, of which our packets need 18 and their sealing 33 (`server/src/seal.rs`).
const FRAGMENT: usize = 940;
/// The client's window is 8 (`StreamSettings`).
const WINDOW: usize = 8;
const MAX_TRIES: u32 = 12;
/// How far ahead of the next packet one may come, and how much may wait to be put together or be sent.
const MAX_AHEAD: u16 = 64;
pub const MAX_MESSAGE: usize = 64 * 1024;
const MAX_QUEUED: usize = 1024;
/// The client gives up a silent peer after 60 s and pings every 10 s.
const SILENCE: Duration = Duration::from_secs(60);

/// Why a connection ended.
#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum End {
    /// the client said so
    Left,
    Silent,
    /// it is there, but doesn't acknowledge
    Deaf,
    /// what it sends or asks for can't be handled
    Broken,
}

struct Sent {
    packet: Packet,
    due: Instant,
    tries: u32,
}

pub struct Endpoint {
    /// the client's session number and the signature it wants to see
    pub client_session: u8,
    client_signature: u32,
    /// ours
    session: u8,
    signature: u32,
    local: u8,
    remote: u8,
    next_in: u16,
    ahead: BTreeMap<u16, Packet>,
    partial: Vec<u8>,
    next_fragment: u8,
    next_out: u16,
    waiting: VecDeque<Packet>,
    sent: BTreeMap<u16, Sent>,
    last_heard: Instant,
    end: Option<End>,
}

impl Endpoint {
    /// For a `Connect` packet whose signature the caller has checked.
    pub fn accept(connect: &Packet, session: u8, now: Instant) -> Endpoint {
        Endpoint {
            client_session: connect.session,
            client_signature: connect.connection_signature,
            session,
            signature: connect.signature,
            local: connect.destination,
            remote: connect.source,
            next_in: connect.sequence.wrapping_add(1),
            ahead: BTreeMap::new(),
            partial: Vec::new(),
            next_fragment: 1,
            next_out: 1,
            waiting: VecDeque::new(),
            sent: BTreeMap::new(),
            last_heard: now,
            end: None,
        }
    }

    pub fn end(&self) -> Option<End> {
        self.end
    }

    fn stamp(&self, mut packet: Packet) -> Packet {
        packet.session = self.session;
        packet.signature = self.client_signature;
        packet
    }

    /// The answer to the `Connect` this endpoint was made for, also when it comes again.
    pub fn accepted(&self, connect: &Packet) -> Packet {
        self.stamp(Packet::reply(connect, ACK))
    }

    /// Takes in a packet. Whole messages go to `messages`, packets to send to `out`.
    pub fn receive(&mut self, packet: Packet, now: Instant, messages: &mut Vec<Vec<u8>>, out: &mut Vec<Packet>) {
        if self.end.is_some() || packet.signature != self.signature || packet.session != self.client_session {
            return;
        }
        self.last_heard = now;
        if packet.has(ACK) {
            if self.sent.remove(&packet.sequence).is_some() {
                self.fill_window(now, out);
            }
            return;
        }
        let distance = packet.sequence.wrapping_sub(self.next_in);
        if packet.has(RELIABLE) && (MAX_AHEAD..0x8000).contains(&distance) {
            return; // not acknowledged, so it comes again
        }
        if packet.has(NEED_ACK) {
            out.push(self.stamp(Packet::reply(&packet, ACK)));
        }
        match packet.kind {
            Kind::Disconnect => self.end = Some(End::Left),
            Kind::Data if packet.has(RELIABLE) && distance < MAX_AHEAD => {
                self.ahead.entry(packet.sequence).or_insert(packet);
                while let Some(next) = self.ahead.remove(&self.next_in) {
                    self.next_in = self.next_in.wrapping_add(1);
                    self.assemble(next, messages);
                }
            }
            _ => {}
        }
    }

    /// `PRUDPEndPoint::Defrag`
    fn assemble(&mut self, packet: Packet, messages: &mut Vec<Vec<u8>>) {
        if packet.fragment != 0 && packet.fragment != self.next_fragment
            || self.partial.len() + packet.payload.len() > MAX_MESSAGE
        {
            self.end = Some(End::Broken); // the reliable stream can't continue from here
            return;
        }
        self.partial.extend(packet.payload);
        if packet.fragment == 0 {
            messages.push(std::mem::take(&mut self.partial));
            self.next_fragment = 1;
        } else {
            self.next_fragment = self.next_fragment.checked_add(1).unwrap_or(1);
        }
    }

    pub fn send(&mut self, message: &[u8], now: Instant, out: &mut Vec<Packet>) {
        let count = message.len().div_ceil(FRAGMENT);
        if self.waiting.len() + count > MAX_QUEUED {
            self.end = Some(End::Broken); // it asks without reading the answers
            return;
        }
        let mut number = 0u8;
        for (i, part) in message.chunks(FRAGMENT).enumerate() {
            number = number.checked_add(1).unwrap_or(1);
            self.waiting.push_back(Packet {
                source: self.local,
                destination: self.remote,
                kind: Kind::Data,
                flags: RELIABLE | NEED_ACK,
                session: self.session,
                signature: self.client_signature,
                sequence: 0,
                connection_signature: 0,
                fragment: if i + 1 == count { 0 } else { number },
                payload: part.to_vec(),
            });
        }
        self.fill_window(now, out);
    }

    fn fill_window(&mut self, now: Instant, out: &mut Vec<Packet>) {
        while self.sent.len() < WINDOW {
            let Some(mut packet) = self.waiting.pop_front() else { return };
            packet.sequence = self.next_out;
            self.next_out = self.next_out.wrapping_add(1);
            out.push(packet.clone());
            self.sent.insert(packet.sequence, Sent { packet, due: now + Duration::from_millis(300), tries: 1 });
        }
    }

    /// Sends again what wasn't acknowledged in time, and gives up a client that is gone.
    pub fn tick(&mut self, now: Instant, out: &mut Vec<Packet>) {
        if now.duration_since(self.last_heard) > SILENCE {
            self.end = Some(End::Silent);
        }
        for sent in self.sent.values_mut().filter(|s| s.due <= now) {
            if sent.tries >= MAX_TRIES {
                self.end = Some(End::Deaf);
                return;
            }
            sent.tries += 1;
            sent.due = now + Duration::from_millis(300) * sent.tries;
            out.push(sent.packet.clone());
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn connect() -> Packet {
        Packet {
            source: 0x3f, destination: 0x31, kind: Kind::Connect, flags: RELIABLE | NEED_ACK, session: 5, signature: 77,
            sequence: 1, connection_signature: 88, fragment: 0, payload: vec![],
        }
    }

    fn data(sequence: u16, fragment: u8, payload: &[u8]) -> Packet {
        Packet { kind: Kind::Data, sequence, fragment, payload: payload.to_vec(), ..connect() }
    }

    #[test]
    fn out_of_order_repeated_and_in_parts() {
        let now = Instant::now();
        let mut e = Endpoint::accept(&connect(), 9, now);
        let (mut messages, mut out) = (vec![], vec![]);
        for p in [data(3, 0, b"cd"), data(3, 0, b"cd"), data(2, 1, b"ab"), data(2, 1, b"ab"), data(4, 0, b"e")] {
            e.receive(p, now, &mut messages, &mut out);
        }
        assert_eq!(messages, [b"abcd".to_vec(), b"e".to_vec()]);
        assert_eq!(out.len(), 5, "every one is acknowledged");
        assert!(out.iter().all(|p| p.has(ACK) && p.signature == 88 && p.session == 9));
        e.receive(Packet { signature: 1, ..data(5, 0, b"x") }, now, &mut messages, &mut out);
        assert_eq!((messages.len(), out.len()), (2, 5), "a wrong signature is ignored");
    }

    #[test]
    fn window_and_retransmission() {
        let now = Instant::now();
        let mut e = Endpoint::accept(&connect(), 9, now);
        let mut out = vec![];
        e.send(&vec![1; FRAGMENT * 10], now, &mut out);
        assert_eq!(out.len(), WINDOW);
        assert_eq!(out.iter().map(|p| p.fragment).collect::<Vec<_>>(), (1..=8).collect::<Vec<_>>());
        let first = out[0].clone();
        out.clear();
        e.receive(Packet { flags: ACK, ..data(first.sequence, 0, b"") }, now, &mut vec![], &mut out);
        assert_eq!(out.len(), 1, "one more fits");
        out.clear();
        e.tick(now + Duration::from_secs(1), &mut out);
        assert_eq!(out.len(), WINDOW);
        for i in 0..200 {
            e.tick(now + Duration::from_secs(1 + i), &mut out);
        }
        assert_eq!(e.end(), Some(End::Deaf));
    }
}
