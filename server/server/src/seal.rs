//! The sealed way between the server and a game: Noise_NK_25519_ChaChaPoly_BLAKE2b, by the `snow` crate. The game's end is `enhanced/online/seal.cpp`,
//! the messages are in docs/online.md, "Sealed". The game knows our public key, so nobody else can pass for us, and every
//! session has keys of its own.

use snow::params::NoiseParams;
use snow::{Builder, StatelessTransportState};
use std::collections::HashMap;
use std::net::{IpAddr, SocketAddr};
use std::time::{Duration, Instant};

pub const MAGIC: &[u8; 4] = b"FC4S";
const HELLO: u8 = 1;
const ANSWER: u8 = 2;
const DATA: u8 = 3;
const PROLOGUE: &[u8] = b"FC4S1";
const HELLO_SIZE: usize = 57;
const HEAD: usize = 17;
const TAG: usize = 16;
/// What sealing adds to a datagram.
pub const MORE: usize = HEAD + TAG;

/// A game has two: one for the calls, one for the way to the other players.
const MOST_SESSIONS: usize = 4096;
const MOST_FROM_ONE_ADDRESS: usize = 128;
/// A session that nothing has come through yet, and one that has been silent. A connection is given up after 60 s of silence.
const TIME_TO_START: Duration = Duration::from_secs(10);
const SILENCE: Duration = Duration::from_secs(90);
/// A hello costs two multiplications on the curve, a fraction of a millisecond. More than this many in a second aren't answered, so that whoever floods
/// us with them keeps newcomers out, but not the players who are here from playing.
const MOST_HELLOS: u32 = 500;

pub type Id = u32;
pub type Key = [u8; 32];

fn params() -> NoiseParams {
    "Noise_NK_25519_ChaChaPoly_BLAKE2b".parse().expect("a name that snow knows")
}

/// A new private key and its public one.
pub fn new_key() -> Result<(Key, Key), snow::Error> {
    let pair = Builder::new(params()).generate_keypair()?;
    Ok((pair.private.try_into().expect("32 bytes"), pair.public.try_into().expect("32 bytes")))
}

pub fn hex(key: &Key) -> String {
    key.iter().map(|b| format!("{b:02x}")).collect()
}

struct Session {
    keys: StatelessTransportState,
    address: SocketAddr,
    sent: u64,
    /// the highest number that came, plus 1, and which of the 64 up to it did
    newest: u64,
    window: u64,
    last: Instant,
}

impl Session {
    fn was_here(&self, at: u64) -> bool {
        at <= self.newest && (self.newest - at >= 64 || self.window >> (self.newest - at) & 1 == 1)
    }

    fn remember(&mut self, at: u64) {
        if at > self.newest {
            let ahead = at - self.newest;
            self.window = if ahead < 64 { self.window << ahead | 1 } else { 1 };
            self.newest = at;
        } else {
            self.window |= 1 << (self.newest - at);
        }
    }
}

pub struct Seals {
    private: Key,
    sessions: HashMap<Id, Session>,
    second: Option<Instant>,
    hellos: u32,
}

#[derive(Debug, PartialEq, Eq)]
pub enum Taken {
    Nothing,
    /// to be sent back to where the datagram came from
    Answer(Vec<u8>),
    /// what the game sent, through this session
    Data(Id, Vec<u8>),
}

impl Seals {
    pub fn new(private: Key) -> Seals {
        Seals { private, sessions: HashMap::new(), second: None, hellos: 0 }
    }

    pub fn take(&mut self, data: &[u8], from: SocketAddr, now: Instant) -> Taken {
        if data.len() < MORE || !data.starts_with(MAGIC) {
            return Taken::Nothing;
        }
        match data[4] {
            HELLO if data.len() == HELLO_SIZE => self.hello(&data[5..53], from, now).map_or(Taken::Nothing, Taken::Answer),
            DATA => self.open(data, from, now).unwrap_or(Taken::Nothing),
            _ => Taken::Nothing,
        }
    }

    fn hello(&mut self, message: &[u8], from: SocketAddr, now: Instant) -> Option<Vec<u8>> {
        if self.second.is_none_or(|s| now.duration_since(s) >= Duration::from_secs(1)) {
            (self.second, self.hellos) = (Some(now), 0);
        }
        self.hellos += 1;
        if self.hellos > MOST_HELLOS || self.sessions.len() >= MOST_SESSIONS || self.from(from.ip()) >= MOST_FROM_ONE_ADDRESS {
            return None;
        }
        let mut noise = Builder::new(params()).prologue(PROLOGUE).ok()?.local_private_key(&self.private).ok()?.build_responder().ok()?;
        let mut nothing = [0; 64];
        noise.read_message(message, &mut nothing).ok()?;
        let mut id = [0; 4];
        loop {
            getrandom::getrandom(&mut id).ok()?;
            if !self.sessions.contains_key(&Id::from_le_bytes(id)) {
                break;
            }
        }
        let mut answer = MAGIC.to_vec();
        answer.push(ANSWER);
        answer.extend(id);
        let mut reply = [0; 64];
        let n = noise.write_message(&[], &mut reply).ok()?;
        answer.extend(&reply[..n]);
        debug_assert_eq!(answer.len(), HELLO_SIZE, "no longer than the question, so a forged sender gains nothing");
        let keys = noise.into_stateless_transport_mode().ok()?;
        self.sessions.insert(Id::from_le_bytes(id), Session { keys, address: from, sent: 0, newest: 0, window: 0, last: now });
        Some(answer)
    }

    fn from(&self, ip: IpAddr) -> usize {
        self.sessions.values().filter(|s| s.address.ip() == ip).count()
    }

    fn open(&mut self, data: &[u8], from: SocketAddr, now: Instant) -> Option<Taken> {
        let id = Id::from_le_bytes(data[5..9].try_into().ok()?);
        let number = u64::from_le_bytes(data[9..HEAD].try_into().ok()?);
        let at = number.checked_add(1)?;
        let session = self.sessions.get_mut(&id)?;
        if session.was_here(at) {
            return None;
        }
        let mut plain = vec![0; data.len() - HEAD];
        let n = session.keys.read_message(number, &data[HEAD..], &mut plain).ok()?;
        plain.truncate(n);
        if at > session.newest {
            session.address = from; // a router may give a game another port at any time
        }
        session.remember(at);
        session.last = now;
        Some(Taken::Data(id, plain))
    }

    /// The datagram to send, and where to.
    pub fn protect(&mut self, id: Id, plain: &[u8]) -> Option<(SocketAddr, Vec<u8>)> {
        let session = self.sessions.get_mut(&id)?;
        let mut out = MAGIC.to_vec();
        out.push(DATA);
        out.extend(id.to_le_bytes());
        out.extend(session.sent.to_le_bytes());
        out.resize(HEAD + plain.len() + TAG, 0);
        session.keys.write_message(session.sent, plain, &mut out[HEAD..]).ok()?;
        session.sent += 1;
        Some((session.address, out))
    }

    pub fn address(&self, id: Id) -> Option<SocketAddr> {
        self.sessions.get(&id).map(|s| s.address)
    }

    /// Forgets sessions that are over. The ids of those that go.
    pub fn tick(&mut self, now: Instant) -> Vec<Id> {
        let over = |s: &Session| now.duration_since(s.last) > if s.newest == 0 { TIME_TO_START } else { SILENCE };
        let gone: Vec<Id> = self.sessions.iter().filter(|(_, s)| over(s)).map(|(id, _)| *id).collect();
        for id in &gone {
            self.sessions.remove(id);
        }
        gone
    }
}

/// The game's end, for tests.
pub struct Client {
    noise: Option<snow::HandshakeState>,
    open: Option<(Id, StatelessTransportState)>,
    sent: u64,
}

impl Client {
    pub fn new(server: &Key) -> (Client, Vec<u8>) {
        let mut noise = Builder::new(params())
            .prologue(PROLOGUE)
            .and_then(|b| b.remote_public_key(server))
            .and_then(|b| b.build_initiator())
            .expect("a key of 32 bytes");
        let mut hello = [MAGIC.as_slice(), &[HELLO]].concat();
        hello.resize(HELLO_SIZE, 0);
        noise.write_message(&[], &mut hello[5..53]).expect("room for 48 bytes");
        (Client { noise: Some(noise), open: None, sent: 0 }, hello)
    }

    pub fn answered(&mut self, answer: &[u8]) -> bool {
        if answer.len() != HELLO_SIZE || !answer.starts_with(MAGIC) || answer[4] != ANSWER {
            return false;
        }
        let Some(mut noise) = self.noise.take() else { return false };
        if noise.read_message(&answer[9..], &mut [0; 64]).is_err() {
            return false;
        }
        let id = Id::from_le_bytes(answer[5..9].try_into().expect("4 bytes"));
        self.open = noise.into_stateless_transport_mode().ok().map(|t| (id, t));
        self.open.is_some()
    }

    pub fn protect(&mut self, plain: &[u8]) -> Vec<u8> {
        let (id, keys) = self.open.as_ref().expect("after the answer");
        let mut out = [MAGIC.as_slice(), &[DATA], &id.to_le_bytes(), &self.sent.to_le_bytes()].concat();
        out.resize(HEAD + plain.len() + TAG, 0);
        keys.write_message(self.sent, plain, &mut out[HEAD..]).expect("room for it");
        self.sent += 1;
        out
    }

    pub fn open(&self, data: &[u8]) -> Option<Vec<u8>> {
        let (id, keys) = self.open.as_ref()?;
        if data.len() < MORE || !data.starts_with(MAGIC) || data[4] != DATA || data[5..9] != id.to_le_bytes() {
            return None;
        }
        let mut plain = vec![0; data.len() - HEAD];
        let n = keys.read_message(u64::from_le_bytes(data[9..HEAD].try_into().ok()?), &data[HEAD..], &mut plain).ok()?;
        plain.truncate(n);
        Some(plain)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn from(n: u8) -> SocketAddr {
        SocketAddr::from(([203, 0, 113, n], 40000))
    }

    fn opened() -> (Seals, Client, Instant) {
        let (private, public) = new_key().unwrap();
        let (mut seals, now) = (Seals::new(private), Instant::now());
        let (mut client, hello) = Client::new(&public);
        let Taken::Answer(answer) = seals.take(&hello, from(1), now) else { panic!("no answer") };
        assert_eq!(answer.len(), hello.len());
        assert!(client.answered(&answer));
        (seals, client, now)
    }

    #[test]
    fn both_ways_once_each_and_hidden() {
        let (mut seals, mut client, now) = opened();
        let sealed = client.protect(b"the password");
        assert_eq!(sealed.len(), 12 + MORE);
        assert!(!sealed.windows(4).any(|w| w == b"pass"));
        let Taken::Data(id, plain) = seals.take(&sealed, from(1), now) else { panic!() };
        assert_eq!(plain, b"the password");
        assert_eq!(seals.take(&sealed, from(1), now), Taken::Nothing, "the same again");
        let (to, back) = seals.protect(id, b"yes").unwrap();
        assert_eq!((to, client.open(&back).unwrap()), (from(1), b"yes".to_vec()));
    }

    #[test]
    fn any_change_is_noticed() {
        let (mut seals, mut client, now) = opened();
        let sealed = client.protect(b"abc");
        for i in 0..sealed.len() {
            let mut bad = sealed.clone();
            bad[i] ^= 1;
            assert_eq!(seals.take(&bad, from(1), now), Taken::Nothing, "byte {i}");
        }
        for n in 0..sealed.len() {
            assert_eq!(seals.take(&sealed[..n], from(1), now), Taken::Nothing);
        }
        assert!(matches!(seals.take(&sealed, from(1), now), Taken::Data(..)));
    }

    #[test]
    fn only_the_server_that_was_named() {
        let (private, _) = new_key().unwrap();
        let (_, other) = new_key().unwrap();
        let (_, hello) = Client::new(&other);
        assert_eq!(Seals::new(private).take(&hello, from(1), Instant::now()), Taken::Nothing);
    }

    #[test]
    fn out_of_order_and_from_another_port() {
        let (mut seals, mut client, now) = opened();
        let all: Vec<_> = (0..100u8).map(|n| client.protect(&[n])).collect();
        let take = |seals: &mut Seals, n: usize, who| matches!(seals.take(&all[n], from(who), now), Taken::Data(_, p) if p == [n as u8]);
        assert!(take(&mut seals, 2, 1) && take(&mut seals, 0, 1) && take(&mut seals, 1, 1) && !take(&mut seals, 0, 1));
        assert!(take(&mut seals, 90, 2));
        assert!(take(&mut seals, 89, 3) && !take(&mut seals, 26, 1) && take(&mut seals, 27, 1));
        let id = *seals.sessions.keys().next().unwrap();
        assert_eq!(seals.address(id), Some(from(2)), "where the newest came from");
    }

    #[test]
    fn a_flood_of_hellos() {
        let (private, public) = new_key().unwrap();
        let (mut seals, now) = (Seals::new(private), Instant::now());
        let hello = Client::new(&public).1;
        let answered = (0..1000).filter(|_| seals.take(&hello, from(1), now) != Taken::Nothing).count();
        assert_eq!(answered, MOST_FROM_ONE_ADDRESS);
        assert_eq!(seals.take(&hello, from(2), now), Taken::Nothing, "too many in this second");
        assert!(matches!(seals.take(&hello, from(2), now + Duration::from_secs(1)), Taken::Answer(_)));
        assert_eq!(seals.tick(now + Duration::from_secs(12)).len(), MOST_FROM_ONE_ADDRESS + 1, "nothing came through them");
    }
}
