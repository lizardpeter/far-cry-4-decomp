//! The server's process loop over real sockets, with a small client of our own; `tests/online` has the original one.

use fc4_server::accounts::Accounts;
use fc4_server::host::{Host, Settings};
use fc4_server::services::{Outcome, Player, Services};
use rdv::call::{request, result};
use rdv::cipher;
use rdv::endpoint::Endpoint;
use rdv::packet::{Kind, Packet, ACK, NEED_ACK, RELIABLE};
use rdv::wire::{Reader, Uuid, Writer};
use std::net::{SocketAddr, UdpSocket};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::Arc;
use std::time::{Duration, Instant};

const AUTHENTICATION: &str = "SimpleAuthenticationProtocol";
const SESSIONS: &str = "GameSessionProtocol";

struct Server {
    address: SocketAddr,
    stop: Arc<AtomicBool>,
    thread: Option<std::thread::JoinHandle<()>>,
}

fn server(new_accounts: bool) -> Server {
    let accounts = Accounts::in_memory().unwrap();
    accounts.create("Ajay", "correct horse").unwrap();
    accounts.create("Amita", "battery staple").unwrap();
    let socket = UdpSocket::bind("127.0.0.1:0").unwrap();
    let address = socket.local_addr().unwrap();
    let stop = Arc::new(AtomicBool::new(false));
    let (settings, stopped) = (Settings { access_key: "key".into(), new_accounts, log_calls: false }, stop.clone());
    let mut host = Host::new(socket, accounts, settings).unwrap();
    let thread = Some(std::thread::spawn(move || host.run(&stopped).unwrap()));
    Server { address, stop, thread }
}

impl Drop for Server {
    fn drop(&mut self) {
        self.stop.store(true, Ordering::Relaxed);
        self.thread.take().unwrap().join().expect("the server must not panic");
    }
}

struct Client {
    socket: UdpSocket,
    server: SocketAddr,
    seed: u32,
    endpoint: Endpoint,
    calls: u32,
}

fn packet(kind: Kind, signature: u32, connection_signature: u32, session: u8) -> Packet {
    Packet {
        source: 0x3f, destination: 0x31, kind, flags: RELIABLE | NEED_ACK, session, signature, sequence: 0,
        connection_signature, fragment: 0, payload: vec![],
    }
}

/// Sends a packet and waits for its answer.
fn ask(socket: &UdpSocket, server: SocketAddr, seed: u32, p: &Packet) -> Option<Packet> {
    socket.send_to(&p.encode(seed), server).unwrap();
    let mut buffer = [0; 2048];
    let (n, _) = socket.recv_from(&mut buffer).ok()?;
    Packet::decode(&buffer[..n], seed).map(|(p, _)| p)
}

/// The same, sent again until there is one, as the game does: the machine may be busy with the other tests.
fn repeat(socket: &UdpSocket, server: SocketAddr, seed: u32, p: &Packet) -> Packet {
    (0..20).find_map(|_| ask(socket, server, seed, p)).unwrap_or_else(|| panic!("no answer to {:?}", p.kind))
}

impl Client {
    fn connect(server: SocketAddr) -> Client {
        let (socket, seed) = (UdpSocket::bind("127.0.0.1:0").unwrap(), cipher::seed("key"));
        socket.set_read_timeout(Some(Duration::from_millis(500))).unwrap();
        let syn = repeat(&socket, server, seed, &packet(Kind::Syn, 0, 0, 0));
        assert!(syn.has(ACK));
        assert!(ask(&socket, server, seed, &packet(Kind::Connect, !syn.connection_signature, 42, 3)).is_none());
        let connected = repeat(&socket, server, seed, &packet(Kind::Connect, syn.connection_signature, 42, 3));
        assert_eq!((connected.kind, connected.signature), (Kind::Connect, 42));
        // the same code from the other side
        let other_side = Packet {
            source: 0x31, destination: 0x3f, session: connected.session,
            ..packet(Kind::Connect, 42, syn.connection_signature, 0)
        };
        Client { socket, server, seed, endpoint: Endpoint::accept(&other_side, 3, Instant::now()), calls: 0 }
    }

    /// The results of a call, or its error.
    fn call(&mut self, protocol: &str, method: &str, arguments: &Writer) -> Result<Vec<u8>, u32> {
        self.calls += 1;
        let message = request(protocol, &format!("{protocol}::{method}"), self.calls, &[], &arguments.clone().finish());
        let mut out = vec![];
        self.endpoint.send(&message, Instant::now(), &mut out);
        let end = Instant::now() + Duration::from_secs(20);
        while Instant::now() < end {
            for p in out.drain(..) {
                self.socket.send_to(&p.encode(self.seed), self.server).unwrap();
            }
            let (mut buffer, mut messages) = ([0; 2048], vec![]);
            if let Ok((n, _)) = self.socket.recv_from(&mut buffer) {
                for p in Packet::decode_all(&buffer[..n], self.seed) {
                    self.endpoint.receive(p, Instant::now(), &mut messages, &mut out);
                }
            }
            self.endpoint.tick(Instant::now(), &mut out);
            if let Some(m) = messages.first() {
                for p in out.drain(..) {
                    self.socket.send_to(&p.encode(self.seed), self.server).unwrap();
                }
                let mut r = Reader::new(&m[4..]);
                assert_eq!((r.string().unwrap().as_str(), r.u8().unwrap()), (protocol, 0));
                let good = r.u8().unwrap() == 1;
                let (a, b) = (r.u32().unwrap(), if good { 0 } else { r.u32().unwrap() });
                if !good {
                    assert_eq!(b, self.calls);
                    return Err(a);
                }
                assert_eq!(a, self.calls);
                assert_eq!(r.string().unwrap(), format!("{protocol}::{method}*"));
                return Ok(r.bytes(r.left()).unwrap().to_vec());
            }
        }
        panic!("no answer to {method}");
    }

    fn login(&mut self, name: &str, password: &str) -> Result<Uuid, u32> {
        let results = self.call(AUTHENTICATION, "Login_V2", Writer::new().string(name).string(password))?;
        let mut r = Reader::new(&results);
        assert_eq!(r.u32().unwrap(), result::SUCCESS);
        Ok(r.uuid().unwrap())
    }
}

#[test]
fn a_login_and_a_private_match() {
    let server = server(false);
    let (mut host, mut guest) = (Client::connect(server.address), Client::connect(server.address));
    assert_eq!(host.call(SESSIONS, "GetSession_V1", Writer::new().u32(1).u32(1)), Err(result::ACCESS_DENIED));
    assert_eq!(host.login("Ajay", "wrong"), Err(result::INVALID_CREDENTIALS));
    assert_eq!(host.login("Nobody", "correct horse"), Err(result::INVALID_CREDENTIALS));
    let ajay = host.login("Ajay", "correct horse").unwrap();
    let amita = guest.login("amita", "battery staple").expect("names don't depend on case");
    assert_ne!(ajay, amita);
    let urls = |w: &mut Writer| {
        w.u32(1).string("prudp:/address=127.0.0.1;port=9200;type=2").clone()
    };
    host.call(SESSIONS, "RegisterURLs_V1", &urls(&mut Writer::new())).unwrap();

    let mut arguments = Writer::new();
    arguments.u32(1).u32(3);
    for (id, value) in [(3u32, 4u32), (4, 0), (0x78, 3)] {
        arguments.u32(id).u32(value);
    }
    let made = host.call(SESSIONS, "CreateSession_V1", &arguments).unwrap();
    let id = u32::from_le_bytes(made[4..].try_into().unwrap());
    let join = |who: Uuid| Writer::new().u32(1).u32(id).u32(1).uuid(&who).u32(0).clone();
    host.call(SESSIONS, "AddParticipants_V1", &join(ajay)).unwrap();
    let found = guest.call(SESSIONS, "SearchSessions_V1", Writer::new().u32(1).u32(0).u32(1).u32(0x78).u32(3)).unwrap();
    let mut r = Reader::new(&found);
    assert_eq!([r.u32().unwrap(), r.u32().unwrap(), r.u32().unwrap()], [1, 1, id]);
    assert_eq!(r.uuid().unwrap(), ajay);
    assert_eq!(r.list(8, 2, |r| r.string()).unwrap(), ["prudp:/address=127.0.0.1;port=9200;type=2"]);
    guest.call(SESSIONS, "AddParticipants_V1", &join(amita)).unwrap();
    assert_eq!(guest.call("NewsProtocol", "GetChannels_V1", &Writer::new()), Err(result::NOT_IMPLEMENTED));

    // the same account from elsewhere: the first connection is closed, so its session goes to the player who is left
    let mut again = Client::connect(server.address);
    assert_eq!(again.login("Ajay", "correct horse"), Ok(ajay));
    let left = again.call(SESSIONS, "GetSession_V1", Writer::new().u32(1).u32(id)).unwrap();
    assert_eq!(left[8..24], amita.0);
}

#[test]
fn guessing_passwords_is_slowed_down() {
    let server = server(false);
    let mut client = Client::connect(server.address);
    for i in 0..8 {
        assert_eq!(client.login("Ajay", &format!("guess {i}")), Err(result::INVALID_CREDENTIALS));
    }
    assert_eq!(client.login("Ajay", "correct horse"), Err(result::INVALID_CREDENTIALS), "it has to wait now");
}

#[test]
fn new_accounts_only_if_wanted() {
    let server = server(true);
    let mut client = Client::connect(server.address);
    let id = client.login("Sabal", "golden path").unwrap();
    let mut other = Client::connect(server.address);
    assert_eq!(other.login("Sabal", "another"), Err(result::INVALID_CREDENTIALS));
    assert_eq!(other.login("Sabal", "golden path"), Ok(id));
}

struct Random(u64);

impl Random {
    fn next(&mut self, below: usize) -> usize {
        self.0 ^= self.0 << 13;
        self.0 ^= self.0 >> 7;
        self.0 ^= self.0 << 17;
        (self.0 >> 16) as usize % below
    }
}

#[test]
fn a_flood_of_nonsense() {
    let server = server(false);
    let socket = UdpSocket::bind("127.0.0.1:0").unwrap();
    let mut r = Random(5);
    let good = packet(Kind::Syn, 0, 0, 0).encode(cipher::seed("key"));
    for i in 0..5000 {
        let mut bytes: Vec<u8> = (0..r.next(300)).map(|_| r.next(256) as u8).collect();
        if i % 2 == 0 {
            bytes = good.clone();
            let end = bytes.len() - 4;
            bytes[r.next(end)] = r.next(256) as u8;
            let sum = cipher::checksum(&bytes[..end], cipher::seed("key"));
            bytes[end..].copy_from_slice(&sum.to_le_bytes());
        }
        socket.send_to(&bytes, server.address).unwrap();
    }
    socket.send_to(&vec![0; 60_000], server.address).unwrap();
    std::thread::sleep(Duration::from_millis(200));
    Client::connect(server.address).login("Ajay", "correct horse").unwrap();
}

#[test]
fn calls_with_nonsense_in_them() {
    let accounts = Accounts::in_memory().unwrap();
    let account = accounts.create("Ajay", "correct horse").unwrap();
    let (who, peer) = (account.id, "127.0.0.1:9".parse().unwrap());
    let mut s = Services::default();
    s.players.insert(who, Player { account, connection: 1, urls: vec![], game_address: None });
    let mut r = Random(6);
    let methods = ["CreateSession", "UpdateSession", "GetSession", "SearchSessions", "SearchSessionsWithParticipants",
        "AddParticipants", "RemoveParticipants", "GetParticipants", "RegisterURLs", "AbandonSession", "SplitSession"];
    let mut done = [0; 2];
    for i in 0..60_000 {
        // mostly small numbers, so that some of it makes sense
        let mut w = Writer::new();
        for _ in 0..r.next(12) {
            match r.next(8) {
                0 => w.uuid(&who),
                1 => w.u32(r.next(1 << 32) as u32),
                2 => w.string("prudp:/address=1.2.3.4"),
                3 => w.u8(r.next(256) as u8),
                _ => w.u32(r.next(4) as u32),
            };
        }
        let method = format!("{SESSIONS}::{}_V1", methods[r.next(methods.len())]);
        let mut message = request(SESSIONS, &method, i, &[], &w.finish());
        if i % 8 == 0 {
            let at = r.next(message.len());
            message[at] = r.next(256) as u8;
        }
        let logged_in = i % 5 != 0;
        if let Some(Outcome::Answer(a)) = s.handle(&message, logged_in.then_some(who), peer) {
            assert!(a.len() <= 1 << 20, "{} bytes", a.len());
            let mut r = Reader::new(&a);
            assert_eq!(r.u32().unwrap() as usize, r.left());
            r.string().unwrap();
            r.u8().unwrap();
            let good = r.u8().unwrap() == 1;
            assert!(logged_in || !good);
            done[good as usize] += 1;
        }
    }
    assert!(done[0] > 1000 && done[1] > 1000, "failed and done: {done:?}");
}
