//! Tells two games where the other is, so that each opens its router for the other, and passes on what they send until
//! they have found a direct way or if there is none. The other end is `enhanced/online/paths.cpp`; the messages are in
//! docs/online.md, "From player to player". They come to the same port as the calls: a call's packet never starts with
//! [`MAGIC`], and neither does a sealed datagram.
//!
//! What a game and we say to each other is sealed as the calls are (`seal`), in a session of its own. What we pass on from
//! game to game is sealed by them with keys that we don't have: we only give each the other's public key.

use crate::seal::Id;
use std::collections::HashMap;
use std::net::{IpAddr, Ipv4Addr, SocketAddr, SocketAddrV4};
use std::time::{Duration, Instant};

pub const MAGIC: &[u8; 4] = b"FC4T";
const HELLO: u8 = 1;
const CALL: u8 = 2;
const RELAY: u8 = 3;
const WELCOME: u8 = 4;
const PEER: u8 = 5;
const RELAYED: u8 = 6;

/// A game says hello every 10 seconds.
const LEASE: Duration = Duration::from_secs(45);
const MOST_LEASES: usize = 4096;
const MOST_FROM_ONE_ADDRESS: usize = 32;
/// A second's worth of one game's packets to all others. A match of ten needs a fraction of it.
const MOST_BYTES: usize = 512 * 1024;
/// A packet of the game, with its port and what sealing adds.
const LONGEST: usize = 1500 + 2 + 24;

/// The addresses games give themselves: 240.0.0.0/4, which no network uses.
pub fn is_game_address(address: Ipv4Addr) -> bool {
    address.octets()[0] >= 240 && !address.is_broadcast()
}

struct Lease {
    /// Who said hello first keeps the address: only it knows this.
    secret: [u8; 8],
    /// the sealed session its last hello came through
    session: Id,
    /// the game's public key, for the others
    key: [u8; 32],
    seen: SocketAddrV4,
    /// the game's address in its own network, for a player in the same one
    local: [u8; 6],
    last: Instant,
    second: Instant,
    bytes: usize,
}

#[derive(Default)]
pub struct Tunnel {
    leases: HashMap<Ipv4Addr, Lease>,
}

fn address(b: &[u8]) -> Ipv4Addr {
    Ipv4Addr::from(u32::from_le_bytes(b[..4].try_into().expect("4 bytes")))
}

fn put(out: &mut Vec<u8>, address: Ipv4Addr, port: u16) {
    out.extend(u32::from(address).to_le_bytes());
    out.extend(port.to_le_bytes());
}

fn message(kind: u8) -> Vec<u8> {
    let mut m = MAGIC.to_vec();
    m.push(kind);
    m
}

impl Tunnel {
    /// What came through the sealed session `from`, whose datagram came from `seen`. The answers go through such sessions, too.
    /// `player` says whether an address is that of somebody who is logged in; nobody else is introduced.
    pub fn receive_sealed(
        &mut self,
        data: &[u8],
        from: Id,
        seen: SocketAddr,
        player: impl Fn(Ipv4Addr) -> bool,
        now: Instant,
    ) -> Vec<(Id, Vec<u8>)> {
        let SocketAddr::V4(seen) = seen else { return vec![] };
        if data.len() < 9 || !data.starts_with(MAGIC) {
            return vec![];
        }
        let (own, body) = (address(&data[5..9]), &data[9..]);
        match data[4] {
            HELLO if body.len() == 46 && is_game_address(own) => self.hello(own, body, from, seen, now),
            CALL if body.len() == 4 => {
                let peer = address(body);
                if self.leases.get(&own).is_none_or(|l| l.session != from) || own == peer || !player(own) || !player(peer) {
                    return vec![];
                }
                self.introduce(own, peer)
            }
            _ => vec![],
        }
    }

    /// A packet to pass on, as it is, and where to. It is shorter than it came, so a forged sender gains nothing; and what
    /// isn't really the named game's doesn't open at the other end.
    pub fn relay(&mut self, data: &[u8], from: SocketAddr, player: impl Fn(Ipv4Addr) -> bool, now: Instant) -> Option<(SocketAddr, Vec<u8>)> {
        let SocketAddr::V4(from) = from else { return None };
        if data.len() <= 13 || data.len() > 13 + LONGEST || !data.starts_with(MAGIC) || data[4] != RELAY {
            return None;
        }
        let (own, peer) = (address(&data[5..9]), address(&data[9..13]));
        let lease = self.leases.get_mut(&own).filter(|l| l.seen == from)?;
        if now.duration_since(lease.second) >= Duration::from_secs(1) {
            (lease.second, lease.bytes) = (now, 0);
        }
        lease.bytes += data.len();
        if lease.bytes > MOST_BYTES || own == peer || !player(own) || !player(peer) {
            return None;
        }
        let to = self.leases.get(&peer)?;
        let mut m = message(RELAYED);
        m.extend(&data[5..9]);
        m.extend(&data[13..]);
        Some((to.seen.into(), m))
    }

    fn hello(&mut self, own: Ipv4Addr, body: &[u8], session: Id, seen: SocketAddrV4, now: Instant) -> Vec<(Id, Vec<u8>)> {
        let secret: [u8; 8] = body[..8].try_into().expect("8 bytes");
        let local: [u8; 6] = body[8..14].try_into().expect("6 bytes");
        let key: [u8; 32] = body[14..].try_into().expect("32 bytes");
        match self.leases.get_mut(&own) {
            Some(l) if l.secret != secret => return vec![],
            Some(l) => (l.session, l.key, l.seen, l.local, l.last) = (session, key, seen, local, now),
            None => {
                let from_there = self.leases.values().filter(|l| l.seen.ip() == seen.ip()).count();
                if self.leases.len() >= MOST_LEASES || from_there >= MOST_FROM_ONE_ADDRESS {
                    return vec![];
                }
                self.leases.insert(own, Lease { secret, session, key, seen, local, last: now, second: now, bytes: 0 });
            }
        }
        let mut m = message(WELCOME);
        m.extend(u32::from(own).to_le_bytes());
        vec![(session, m)]
    }

    /// Both learn of each other at the same time, because a router lets in only answers to what went out.
    fn introduce(&self, a: Ipv4Addr, b: Ipv4Addr) -> Vec<(Id, Vec<u8>)> {
        let (Some(at), Some(bt)) = (self.leases.get(&a), self.leases.get(&b)) else { return vec![] };
        let tell = |to: &Lease, peer: Ipv4Addr, l: &Lease| {
            let mut m = message(PEER);
            m.extend(u32::from(peer).to_le_bytes());
            put(&mut m, *l.seen.ip(), l.seen.port());
            m.extend(l.local);
            m.extend(l.key);
            (to.session, m)
        };
        vec![tell(at, b, bt), tell(bt, a, at)]
    }

    pub fn tick(&mut self, now: Instant) {
        self.leases.retain(|_, l| now.duration_since(l.last) < LEASE);
    }
}

/// The game address in a player's URL, if it is one.
pub fn game_address(url: &str) -> Option<Ipv4Addr> {
    let value = url.split([';', '/']).find_map(|p| p.strip_prefix("address="))?;
    match value.parse() {
        Ok(IpAddr::V4(a)) if is_game_address(a) => Some(a),
        _ => None,
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const A: Ipv4Addr = Ipv4Addr::new(240, 0, 0, 1);
    const B: Ipv4Addr = Ipv4Addr::new(250, 1, 2, 3);

    fn from(n: u8) -> SocketAddr {
        SocketAddr::from(([203, 0, 113, n], 40000 + n as u16))
    }
    fn hello(own: Ipv4Addr, secret: u8) -> Vec<u8> {
        let mut m = message(HELLO);
        m.extend(u32::from(own).to_le_bytes());
        m.extend([secret; 8]);
        put(&mut m, Ipv4Addr::new(192, 168, 0, secret), 9000);
        m.extend([secret + 100; 32]);
        m
    }
    fn call(own: Ipv4Addr, peer: Ipv4Addr) -> Vec<u8> {
        let mut m = message(CALL);
        m.extend(u32::from(own).to_le_bytes());
        m.extend(u32::from(peer).to_le_bytes());
        m
    }
    fn relay(own: Ipv4Addr, peer: Ipv4Addr, size: usize) -> Vec<u8> {
        let mut m = message(RELAY);
        m.extend(u32::from(own).to_le_bytes());
        m.extend(u32::from(peer).to_le_bytes());
        m.resize(m.len() + size, 7);
        m
    }

    #[test]
    fn introduces_players_only() {
        let (mut t, now) = (Tunnel::default(), Instant::now());
        assert_eq!(t.receive_sealed(&hello(A, 1), 11, from(1), |_| false, now).len(), 1);
        t.receive_sealed(&hello(B, 2), 22, from(2), |_| false, now);
        assert!(t.receive_sealed(&call(A, B), 11, from(1), |a| a == A, now).is_empty(), "B isn't logged in");
        assert!(t.receive_sealed(&call(A, B), 22, from(1), |_| true, now).is_empty(), "not A's session");
        let out = t.receive_sealed(&call(A, B), 11, from(1), |_| true, now);
        assert_eq!((out[0].0, out[1].0), (11, 22), "each through its own session");
        assert_eq!(out[0].1[9..15], [2, 113, 0, 203, 0x42, 0x9C], "to A: where B was seen");
        assert_eq!(out[1].1[15..19], [1, 0, 168, 192], "to B: A's own address");
        assert_eq!((&out[0].1[21..], &out[1].1[21..]), (&[102; 32][..], &[101; 32][..]), "and each the other's key");
    }

    #[test]
    fn an_address_stays_with_its_first_owner() {
        let (mut t, now) = (Tunnel::default(), Instant::now());
        t.receive_sealed(&hello(A, 1), 11, from(1), |_| true, now);
        assert!(t.receive_sealed(&hello(A, 2), 22, from(2), |_| true, now).is_empty());
        assert_eq!(t.receive_sealed(&hello(A, 1), 33, from(3), |_| true, now)[0].0, 33, "a new session, elsewhere");
        t.receive_sealed(&hello(B, 2), 22, from(2), |_| true, now);
        assert!(t.relay(&relay(B, A, 9), from(2), |_| true, now).is_some_and(|m| m.0 == from(3)));
        t.tick(now + LEASE);
        assert_eq!(t.receive_sealed(&hello(A, 2), 22, from(2), |_| true, now).len(), 1);
    }

    #[test]
    fn passes_on() {
        let (mut t, now) = (Tunnel::default(), Instant::now());
        t.receive_sealed(&hello(A, 1), 11, from(1), |_| true, now);
        t.receive_sealed(&hello(B, 2), 22, from(2), |_| true, now);
        let (to, m) = t.relay(&relay(A, B, 100), from(1), |_| true, now).unwrap();
        assert_eq!((to, m.len()), (from(2), 109));
        assert_eq!(m[5..9], u32::from(A).to_le_bytes());
        assert!(t.relay(&relay(A, B, 100), from(3), |_| true, now).is_none(), "from elsewhere");
        assert!(t.relay(&relay(A, B, 100), from(1), |a| a == B, now).is_none(), "A isn't logged in");
        assert!(t.relay(&relay(A, B, LONGEST + 1), from(1), |_| true, now).is_none(), "too long");
        let passed = (0..1000).filter(|_| t.relay(&relay(A, B, 1400), from(1), |_| true, now).is_some()).count();
        assert!(passed < 400, "{passed} in a second");
        let later = now + Duration::from_secs(1);
        assert!(t.relay(&relay(A, B, 100), from(1), |_| true, later).is_some());
    }

    #[test]
    fn nonsense() {
        let (mut t, now) = (Tunnel::default(), Instant::now());
        for good in [hello(A, 1), call(A, B), relay(A, B, 3)] {
            for n in 0..good.len() {
                assert!(t.receive_sealed(&good[..n], 11, from(1), |_| true, now).is_empty());
                assert!(t.relay(&good[..n], from(1), |_| true, now).is_none());
            }
        }
        assert!(t.relay(&hello(A, 1), from(1), |_| true, now).is_none(), "in the clear only packets to pass on");
        assert!(t.leases.is_empty());
        assert!(t.receive_sealed(&hello(Ipv4Addr::new(10, 0, 0, 1), 1), 11, from(1), |_| true, now).is_empty());
        assert_eq!(game_address("prudp:/address=240.0.0.1;port=9000;type=2"), Some(A));
        assert_eq!(game_address("prudp:/port=1;address=10.0.0.1"), None);
    }
}
