//! The server's socket and connections. One thread does everything but checking passwords, which another does because
//! each takes tens of milliseconds.

use crate::accounts::{Account, Accounts, Error};
use crate::seal::{self, Seals, Taken};
use crate::services::{self, Outcome, Player, Services};
use crate::tunnel::{self, Tunnel};
use rdv::call::{self, Request};
use rdv::cipher;
use rdv::endpoint::Endpoint;
use rdv::packet::{Kind, Packet, ACK, RENDEZVOUS};
use rdv::wire::Uuid;
use std::collections::hash_map::RandomState;
use std::collections::HashMap;
use std::hash::BuildHasher;
use std::io;
use std::net::{IpAddr, SocketAddr, UdpSocket};
use std::sync::atomic::{AtomicBool, Ordering};
use std::sync::mpsc::{sync_channel, Receiver, SyncSender, TrySendError};
use std::thread::JoinHandle;
use std::time::{Duration, Instant};

const MOST_CONNECTIONS: usize = 1024;
const MOST_FROM_ONE_ADDRESS: usize = 32;
/// How long a connection may stay without a login.
const TIME_TO_LOG_IN: Duration = Duration::from_secs(20);
/// Wrong passwords from one address before it has to wait, and for how long.
const MOST_FAILURES: u32 = 8;
const PENALTY: Duration = Duration::from_secs(60);
const MOST_LOGINS_WAITING: usize = 64;
const TICK: Duration = Duration::from_millis(20);
/// How often the players are told what is new about each other.
const FRIENDS: Duration = Duration::from_secs(1);

pub struct Settings {
    /// The word both sides put in the checksum. It keeps other communities' games out, not people.
    pub access_key: String,
    /// An unknown name makes a new account at its first login.
    pub new_accounts: bool,
    /// Print the calls of logged in players. A login isn't one, so no password is printed.
    pub log_calls: bool,
    /// whose public half the players have in their settings
    pub private_key: seal::Key,
}

/// A sealed session, and the port of the library in it.
type Peer = (seal::Id, u8);

struct Connection {
    endpoint: Endpoint,
    since: Instant,
    /// tells this connection from an earlier one of the same peer
    number: u64,
    who: Option<Uuid>,
    checking: bool,
}

struct Check {
    peer: Peer,
    number: u64,
    id: u32,
    name: String,
    password: String,
}

struct Checked {
    peer: Peer,
    number: u64,
    id: u32,
    account: Option<Account>,
}

pub struct Host {
    socket: UdpSocket,
    seed: u32,
    seals: Seals,
    /// the secret of the connection signatures, new at every start
    secret: RandomState,
    connections: HashMap<Peer, Connection>,
    services: Services,
    tunnel: Tunnel,
    failures: HashMap<IpAddr, (u32, Instant)>,
    checks: Option<SyncSender<Check>>,
    checked: Receiver<Checked>,
    checker: Option<JoinHandle<()>>,
    connected: u64,
    log_calls: bool,
}

fn check(accounts: &Accounts, job: &Check, new_accounts: bool) -> Result<Option<Account>, Error> {
    if let Some(account) = accounts.verify(&job.name, &job.password)? {
        return Ok(Some(account));
    }
    if new_accounts {
        return match accounts.create(&job.name, &job.password) {
            Ok(account) => Ok(Some(account)),
            Err(Error::Refused(_)) => Ok(None),
            Err(e) => Err(e),
        };
    }
    Ok(None)
}

impl Host {
    pub fn new(socket: UdpSocket, accounts: Accounts, settings: Settings) -> io::Result<Host> {
        socket.set_read_timeout(Some(TICK))?;
        let (checks, jobs) = sync_channel::<Check>(MOST_LOGINS_WAITING);
        let (results, checked) = sync_channel(MOST_LOGINS_WAITING * 2);
        let new_accounts = settings.new_accounts;
        let checker = std::thread::spawn(move || {
            for job in jobs {
                let account = check(&accounts, &job, new_accounts).unwrap_or_else(|e| {
                    eprintln!("login: {e}");
                    None
                });
                if results.send(Checked { peer: job.peer, number: job.number, id: job.id, account }).is_err() {
                    return;
                }
            }
        });
        Ok(Host {
            socket,
            seed: cipher::seed(&settings.access_key),
            seals: Seals::new(settings.private_key),
            secret: RandomState::new(),
            connections: HashMap::new(),
            services: Services::default(),
            tunnel: Tunnel::default(),
            failures: HashMap::new(),
            checks: Some(checks),
            checked,
            checker: Some(checker),
            connected: 0,
            log_calls: settings.log_calls,
        })
    }

    pub fn run(&mut self, stop: &AtomicBool) -> io::Result<()> {
        let mut buffer = vec![0; 1 << 16]; // any datagram fits: on Windows a cut one is an error
        let mut next_tick = Instant::now();
        let mut next_friends = Instant::now();
        while !stop.load(Ordering::Relaxed) {
            match self.socket.recv_from(&mut buffer) {
                Ok((n, from)) => {
                    let now = Instant::now();
                    if buffer[..n].starts_with(tunnel::MAGIC) {
                        let player = |a| self.services.is_player(a);
                        if let Some((to, message)) = self.tunnel.relay(&buffer[..n], from, player, now) {
                            let _ = self.socket.send_to(&message, to);
                        }
                        continue;
                    }
                    match self.seals.take(&buffer[..n], from, now) {
                        Taken::Nothing => {}
                        Taken::Answer(answer) => {
                            let _ = self.socket.send_to(&answer, from);
                        }
                        Taken::Data(id, data) if data.starts_with(tunnel::MAGIC) => {
                            let player = |a| self.services.is_player(a);
                            for (to, message) in self.tunnel.receive_sealed(&data, id, from, player, now) {
                                if let Some((address, sealed)) = self.seals.protect(to, &message) {
                                    let _ = self.socket.send_to(&sealed, address);
                                }
                            }
                        }
                        Taken::Data(id, data) => {
                            for packet in Packet::decode_all(&data, self.seed) {
                                self.receive(packet, id, now);
                            }
                        }
                    }
                }
                // on Windows a peer that is gone shows as an error of the next receive
                Err(e) if matches!(
                    e.kind(),
                    io::ErrorKind::WouldBlock
                        | io::ErrorKind::TimedOut
                        | io::ErrorKind::Interrupted
                        | io::ErrorKind::ConnectionReset
                ) => {}
                Err(e) => return Err(e),
            }
            while let Ok(done) = self.checked.try_recv() {
                self.finish_login(done);
            }
            let now = Instant::now();
            if now >= next_tick {
                next_tick = now + TICK;
                self.tick(now);
            }
            if now >= next_friends {
                next_friends = now + FRIENDS;
                self.services.update_friends();
            }
            self.send_notices(now);
        }
        Ok(())
    }

    fn send(&mut self, to: seal::Id, packets: &[Packet]) {
        for packet in packets {
            // a packet that can't be sent is as good as lost, and comes again
            if let Some((address, sealed)) = self.seals.protect(to, &packet.encode(self.seed)) {
                let _ = self.socket.send_to(&sealed, address);
            }
        }
    }

    fn address(&self, peer: Peer) -> SocketAddr {
        self.seals.address(peer.0).unwrap_or_else(|| (std::net::Ipv4Addr::UNSPECIFIED, 0).into())
    }

    /// What a client must put in its packets.
    fn signature(&self, peer: Peer) -> u32 {
        self.secret.hash_one(peer) as u32
    }

    fn receive(&mut self, packet: Packet, from: seal::Id, now: Instant) {
        if packet.source >> 4 != RENDEZVOUS || packet.destination >> 4 != RENDEZVOUS {
            return;
        }
        let peer = (from, packet.source);
        match packet.kind {
            Kind::Syn if !packet.has(ACK) => {
                let mut answer = Packet::reply(&packet, ACK);
                answer.connection_signature = self.signature(peer);
                self.send(from, &[answer]);
            }
            Kind::Connect if !packet.has(ACK) => self.connect(packet, peer, now),
            _ => {
                let Some(connection) = self.connections.get_mut(&peer) else { return };
                let (mut messages, mut out) = (vec![], vec![]);
                connection.endpoint.receive(packet, now, &mut messages, &mut out);
                self.send(from, &out);
                for message in messages {
                    self.message(&message, peer, now);
                }
                self.drop_if_closed(peer);
            }
        }
    }

    fn connect(&mut self, packet: Packet, peer: Peer, now: Instant) {
        if packet.signature != self.signature(peer) {
            return;
        }
        if let Some(old) = self.connections.get(&peer) {
            if old.endpoint.client_session == packet.session {
                let again = old.endpoint.accepted(&packet);
                self.send(peer.0, &[again]);
                return;
            }
            self.close(peer);
        }
        let ip = self.address(peer).ip();
        let from_there = self.connections.keys().filter(|p| self.address(**p).ip() == ip).count();
        if self.connections.len() >= MOST_CONNECTIONS || from_there >= MOST_FROM_ONE_ADDRESS {
            return;
        }
        self.connected += 1;
        let endpoint = Endpoint::accept(&packet, self.connected as u8, now);
        self.send(peer.0, &[endpoint.accepted(&packet)]);
        let connection = Connection { endpoint, since: now, number: self.connected, who: None, checking: false };
        self.connections.insert(peer, connection);
    }

    fn message(&mut self, message: &[u8], peer: Peer, now: Instant) {
        let address = self.address(peer);
        let Some(connection) = self.connections.get_mut(&peer) else { return };
        let who = connection.who;
        if who.is_some() && call::is_answer(message) {
            return; // to a notice, which needs none
        }
        match self.services.handle(message, who, address) {
            None => self.close(peer),
            Some(Outcome::Answer(answer)) => {
                if self.log_calls {
                    if let Some(player) = who.and_then(|w| self.services.players.get(&w)) {
                        let code = call::result_of(&answer).unwrap_or(0);
                        if let Ok(r) = Request::parse(message) {
                            let start = message.len() - r.arguments.left();
                            let hex: String = message[start..].iter().map(|b| format!("{b:02x}")).collect();
                            println!("{}: {:?} {code:08X} {hex}", player.account.name, r.method);
                        }
                    }
                }
                self.answer(peer, &answer, now)
            }
            Some(Outcome::Login { id, name, password }) => {
                let waiting = connection.checking;
                connection.checking = true;
                let job = Check { peer, number: connection.number, id, name, password };
                let blocked = self
                    .failures
                    .get(&address.ip())
                    .is_some_and(|(n, last)| *n >= MOST_FAILURES && now.duration_since(*last) < PENALTY);
                let sent = !waiting
                    && !blocked
                    && match self.checks.as_ref().expect("only gone when dropped").try_send(job) {
                        Ok(()) => true,
                        Err(TrySendError::Full(_) | TrySendError::Disconnected(_)) => false,
                    };
                if !sent {
                    if let Some(connection) = self.connections.get_mut(&peer) {
                        connection.checking = waiting;
                    }
                    self.answer(peer, &services::refused(id), now);
                }
            }
        }
    }

    fn finish_login(&mut self, done: Checked) {
        let now = Instant::now();
        let address = self.address(done.peer).ip();
        match &done.account {
            Some(_) => {
                self.failures.remove(&address);
            }
            None => {
                let entry = self.failures.entry(address).or_insert((0, now));
                *entry = (entry.0 + 1, now);
            }
        }
        // the client may be gone by now
        match self.connections.get_mut(&done.peer) {
            Some(c) if c.number == done.number => c.checking = false,
            _ => return,
        }
        let Some(account) = done.account else {
            self.answer(done.peer, &services::refused(done.id), now);
            return;
        };
        // the same account again: the newer connection wins, so that a crashed game can come back at once
        let earlier: Vec<Peer> =
            self.connections.iter().filter(|(_, c)| c.who == Some(account.id)).map(|(p, _)| *p).collect();
        for old in earlier {
            self.close(old);
        }
        if let Some(connection) = self.connections.get_mut(&done.peer) {
            connection.who = Some(account.id);
        }
        let connection = (done.number as u32).max(1);
        println!("{} logged in from {}", account.name, self.address(done.peer));
        self.answer(done.peer, &services::logged_in(done.id, &account), now);
        self.services.players.insert(account.id, Player { account, connection, urls: vec![], game_address: None });
    }

    fn send_notices(&mut self, now: Instant) {
        for (to, message) in self.services.take_notices() {
            let peer = self.connections.iter().find(|(_, c)| c.who == Some(to)).map(|(p, _)| *p);
            if let Some(peer) = peer {
                self.answer(peer, &message, now);
            }
        }
    }

    fn answer(&mut self, peer: Peer, message: &[u8], now: Instant) {
        if let Some(connection) = self.connections.get_mut(&peer) {
            let mut out = vec![];
            connection.endpoint.send(message, now, &mut out);
            self.send(peer.0, &out);
        }
    }

    fn tick(&mut self, now: Instant) {
        let mut all = vec![];
        for (peer, connection) in &mut self.connections {
            let mut out = vec![];
            connection.endpoint.tick(now, &mut out);
            all.push((*peer, out));
        }
        for (peer, out) in all {
            self.send(peer.0, &out);
            let late = |c: &Connection| c.who.is_none() && now.duration_since(c.since) > TIME_TO_LOG_IN;
            if self.connections.get(&peer).is_some_and(late) {
                self.close(peer);
            }
            self.drop_if_closed(peer);
        }
        for gone in self.seals.tick(now) {
            let over: Vec<Peer> = self.connections.keys().filter(|p| p.0 == gone).copied().collect();
            for peer in over {
                self.close(peer);
            }
        }
        self.tunnel.tick(now);
        self.failures.retain(|_, (_, last)| now.duration_since(*last) < PENALTY);
    }

    fn drop_if_closed(&mut self, peer: Peer) {
        let Some(connection) = self.connections.get(&peer) else { return };
        if let Some(end) = connection.endpoint.end() {
            if let Some(player) = connection.who.and_then(|id| self.services.players.get(&id)) {
                println!("{} is gone: {end:?}", player.account.name);
            }
            self.close(peer);
        }
    }

    fn close(&mut self, peer: Peer) {
        if let Some(player) = self.connections.remove(&peer).and_then(|c| c.who) {
            self.services.left(player);
        }
    }
}

impl Drop for Host {
    fn drop(&mut self) {
        self.checks = None; // ends the checker's loop
        while self.checked.try_recv().is_ok() {}
        if let Some(checker) = self.checker.take() {
            let _ = checker.join();
        }
    }
}
