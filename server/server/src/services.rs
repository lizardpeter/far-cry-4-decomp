//! What each call does. A service that isn't here, or a method, is answered with "not implemented", and a call before
//! the login with "access denied".

use crate::accounts::Account;
use crate::tunnel;
use crate::social::{Notices, Presence, Social};
use crate::sessions::{Refusal, Session, Sessions, GAME_SESSION, MOST_PROPERTIES};
use rdv::call::{self, result, Request};
use rdv::wire::{Malformed, Property, Reader, Uuid, Writer};
use std::collections::HashMap;
use std::net::{IpAddr, Ipv4Addr, SocketAddr};
use std::time::Instant;

const AUTHENTICATION: &str = "SimpleAuthenticationProtocol";
const LOCALIZATION: &str = "LocalizationProtocol";
const GAME_SESSIONS: &str = "GameSessionProtocol";
const MOST_URLS: usize = 8;
const LONGEST_URL: usize = 512;
const MOST_IN_A_LIST: usize = 64;

/// Facility 0x12, `TranslateRdVGameSessionErrorCode`
mod session_error {
    pub const INVALID_KEY: u32 = 0x8012_0003;
    pub const HOST_REQUIRED: u32 = 0x8012_0005;
    pub const NO_PUBLIC_SLOT: u32 = 0x8012_0006;
    pub const NOT_IN: u32 = 0x8012_000A;
    pub const ALREADY_IN: u32 = 0x8012_000B;
}

/// Somebody who is logged in.
pub struct Player {
    pub account: Account,
    /// number of the connection. The client makes it the id of its game towards the other games (`peerGUID`), so no two
    /// players may have the same, nor 0.
    pub connection: u32,
    /// where to reach the player's game, see [`reachable`]
    pub urls: Vec<String>,
    /// the one in `urls`
    pub game_address: Option<Ipv4Addr>,
}

#[derive(Default)]
pub struct Services {
    pub sessions: Sessions,
    /// by account; one connection each
    pub players: HashMap<Uuid, Player>,
    social: Social,
}

/// What a connection's call leads to.
pub enum Outcome {
    Answer(Vec<u8>),
    /// The password has to be checked, elsewhere because it takes long. Then answer with [`logged_in`] or [`refused`].
    Login { id: u32, name: String, password: String },
}

enum Failure {
    Code(u32),
    Malformed,
}

impl From<Malformed> for Failure {
    fn from(_: Malformed) -> Self {
        Failure::Malformed
    }
}

impl From<Refusal> for Failure {
    fn from(r: Refusal) -> Self {
        Failure::Code(match r {
            Refusal::NoSuchSession => session_error::INVALID_KEY,
            Refusal::NotHost => session_error::HOST_REQUIRED,
            Refusal::AlreadyIn => session_error::ALREADY_IN,
            Refusal::NotIn => session_error::NOT_IN,
            Refusal::Full => session_error::NO_PUBLIC_SLOT,
            Refusal::NoSuchInvitation | Refusal::Invalid => result::INVALID_ARGUMENT,
        })
    }
}

type Results = Result<Writer, Failure>;

/// The answer to `Login_V2` for an account whose password was right.
pub fn logged_in(id: u32, account: &Account) -> Vec<u8> {
    let mut w = Writer::new();
    w.u32(result::SUCCESS).uuid(&account.id);
    // RVConnectionData: the client only looks for a redirection in the first URL
    w.string("prudp:/address=0.0.0.0;port=0").list(&[], |_, _: &u8| {}).string("").u32(0);
    w.string("");
    call::success(AUTHENTICATION, "SimpleAuthenticationProtocol::Login_V2", id, &w.finish())
}

pub fn refused(id: u32) -> Vec<u8> {
    call::failure(AUTHENTICATION, id, result::INVALID_CREDENTIALS)
}

fn url(r: &mut Reader) -> Result<String, Malformed> {
    let url = r.string()?;
    if url.len() > LONGEST_URL || !url.bytes().all(|b| (0x20..0x7F).contains(&b)) {
        return Err(Malformed);
    }
    Ok(url)
}

fn urls(r: &mut Reader) -> Result<Vec<String>, Malformed> {
    r.list(MOST_URLS, 2, url)
}

fn properties(r: &mut Reader) -> Result<Vec<Property>, Malformed> {
    r.list(MOST_PROPERTIES, 8, |r| r.property())
}

fn players(r: &mut Reader) -> Result<Vec<Uuid>, Malformed> {
    r.list(MOST_IN_A_LIST, 16, |r| r.uuid())
}

/// A `GameSessionKey`: the type of the session and its number.
fn key(r: &mut Reader) -> Result<u32, Failure> {
    match (r.u32()?, r.u32()?) {
        (GAME_SESSION, id) => Ok(id),
        _ => Err(Refusal::NoSuchSession.into()),
    }
}

/// An invitation as its receiver, or its sender when cancelling, names it: the session, the other player, the message
/// and a date.
fn invitation(r: &mut Reader) -> Result<(u32, Uuid), Failure> {
    let (id, other) = (key(r)?, r.uuid()?);
    r.string()?;
    r.u64()?;
    Ok((id, other))
}

/// The addresses of a player's game for the others: its game address (see `tunnel`), which stays the same wherever the
/// player is. Without one, as from a game that connects by itself, what the login came from.
fn reachable(urls: Vec<String>, seen: IpAddr) -> Vec<String> {
    let mut all = vec![];
    for url in urls {
        let Some((scheme, parameters)) = url.split_once(":/") else { continue };
        let game_address = tunnel::game_address(&url).is_some();
        let parameters = parameters.split(';').filter(|p| !p.ends_with('=')).map(|p| match p.split_once('=') {
            Some(("address", _)) if !game_address && !seen.is_loopback() => format!("address={seen}"),
            _ => p.to_string(),
        });
        // Without the empty values: the client reads one as if the next parameter were part of it, and `punchGUID` is
        // empty without a punch client, and `type` follows it.
        all.push(format!("{scheme}:/{}", parameters.collect::<Vec<_>>().join(";")));
    }
    all
}

impl Services {
    /// One message of the connection from `peer`, on which `who` is logged in. `None` for what isn't a call: the
    /// connection isn't worth keeping.
    pub fn handle(&mut self, message: &[u8], who: Option<Uuid>, peer: SocketAddr) -> Option<Outcome> {
        let mut request = Request::parse(message).ok()?;
        let id = request.id;
        let fail = |code| Some(Outcome::Answer(call::failure(&request.protocol, id, code)));
        let method = request.method.strip_prefix(&request.protocol).and_then(|m| m.strip_prefix("::"))?;
        let r = &mut request.arguments;
        let Some(who) = who else {
            if (request.protocol.as_str(), method) != (AUTHENTICATION, "Login_V2") {
                return fail(result::ACCESS_DENIED);
            }
            let (name, password) = (r.string().ok()?, r.string().ok()?);
            return Some(Outcome::Login { id, name, password });
        };
        let results = match request.protocol.as_str() {
            AUTHENTICATION => match method {
                "Register_V1" => self.register(r, who, peer),
                _ => Err(Failure::Code(result::NOT_IMPLEMENTED)),
            },
            // The game says its language after the login, and goes offline if that fails. Nothing here has a language.
            LOCALIZATION if method == "SetLocaleCode_V1" => r.string().map(|_| Writer::new()).map_err(Failure::from),
            GAME_SESSIONS => self.game_sessions(method, r, who, peer.ip()),
            _ => Err(Failure::Code(result::NOT_IMPLEMENTED)),
        };
        match results {
            Ok(w) => Some(Outcome::Answer(call::success(&request.protocol, &request.method, id, &w.finish()))),
            Err(Failure::Code(code)) => fail(code),
            Err(Failure::Malformed) => fail(result::INVALID_ARGUMENT),
        }
    }

    /// Whether it is the game address of somebody who is logged in.
    pub fn is_player(&self, address: Ipv4Addr) -> bool {
        self.players.values().any(|p| p.game_address == Some(address))
    }

    pub fn left(&mut self, player: Uuid) {
        self.players.remove(&player);
        self.sessions.forget(player);
        self.social.left(player);
    }

    /// For every second or so: what the players should know of each other.
    pub fn update_friends(&mut self) {
        let presence = |id: &Uuid, p: &Player| Presence {
            name: p.account.name.clone(),
            session: self.sessions.playing_in(*id).unwrap_or(0),
        };
        let players = self.players.iter().map(|(id, p)| (*id, presence(id, p))).collect();
        self.social.update(&players, &self.sessions);
    }

    /// The calls that the server has to make.
    pub fn take_notices(&mut self) -> Notices {
        self.social.take_notices()
    }

    /// The addresses of the RendezVous connection itself. The answer is how the server sees it from outside.
    fn register(&mut self, r: &mut Reader, who: Uuid, peer: SocketAddr) -> Results {
        urls(r)?;
        let mut w = Writer::new();
        w.u32(result::SUCCESS).u32(self.players.get(&who).map_or(0, |p| p.connection));
        w.string(&format!("prudp:/address={};port={};sid=15;type=3", peer.ip(), peer.port()));
        Ok(w)
    }

    fn found(&self, w: &mut Writer, id: u32, session: &Session) {
        let urls = self.players.get(&session.host).map_or(&[][..], |p| &p.urls);
        w.u32(GAME_SESSION).u32(id).uuid(&session.host);
        w.list(urls, |w, u| {
            w.string(u);
        });
        w.list(&session.properties(), |w, p| {
            w.property(p);
        });
    }

    fn game_sessions(&mut self, method: &str, r: &mut Reader, who: Uuid, from: IpAddr) -> Results {
        let mut w = Writer::new();
        match method {
            "CreateSession_V1" => {
                if r.u32()? != GAME_SESSION {
                    return Err(Failure::Code(result::INVALID_ARGUMENT));
                }
                let id = self.sessions.create(who, &properties(r)?)?;
                w.u32(GAME_SESSION).u32(id);
            }
            "UpdateSession_V1" => {
                let id = key(r)?;
                self.sessions.update(id, who, &properties(r)?)?;
            }
            "GetSession_V1" => {
                let id = key(r)?;
                let session = self.sessions.get(id).ok_or(Refusal::NoSuchSession)?;
                self.found(&mut w, id, session);
            }
            "SearchSessions_V1" => {
                let (kind, _query) = (r.u32()?, r.u32()?);
                let wanted = properties(r)?;
                let found = if kind == GAME_SESSION { self.sessions.search(who, &wanted) } else { vec![] };
                w.list(&found, |w, id| self.found(w, *id, self.sessions.get(*id).expect("just found")));
            }
            "SearchSessionsWithParticipants_V1" => {
                let kind = r.u32()?;
                let wanted = players(r)?;
                let found = if kind == GAME_SESSION { self.sessions.with(&wanted) } else { vec![] };
                w.list(&found, |w, id| {
                    let session = self.sessions.get(*id).expect("just found");
                    self.found(w, *id, session);
                    let of_them: Vec<Uuid> = session.participants().filter(|p| wanted.contains(p)).collect();
                    w.list(&of_them, |w, p| {
                        w.uuid(p);
                    });
                });
            }
            "AddParticipants_V1" => {
                let (id, public, private) = (key(r)?, players(r)?, players(r)?);
                self.sessions.add(id, who, &public, &private)?;
            }
            "RemoveParticipants_V1" => {
                let (id, gone) = (key(r)?, players(r)?);
                self.sessions.remove(id, who, &gone)?;
            }
            "GetParticipants_V1" => {
                let (id, offset, size) = (key(r)?, r.u32()? as usize, r.u32()? as usize);
                let session = self.sessions.get(id).ok_or(Refusal::NoSuchSession)?;
                let some: Vec<Uuid> = session.participants().skip(offset).take(size.min(MOST_IN_A_LIST)).collect();
                w.list(&some, |w, p| {
                    w.uuid(p).list(self.players.get(p).map_or(&[][..], |p| &p.urls), |w, u| {
                        w.string(u);
                    });
                });
            }
            "RegisterURLs_V1" => {
                let urls = urls(r)?;
                let game_address = urls.iter().find_map(|u| tunnel::game_address(u));
                if self.players.iter().any(|(id, p)| *id != who && game_address.is_some() && p.game_address == game_address) {
                    return Err(Failure::Code(result::INVALID_ARGUMENT));
                }
                if let Some(player) = self.players.get_mut(&who) {
                    player.urls = reachable(urls, from);
                    player.game_address = game_address;
                }
            }
            "AbandonSession_V1" => {
                let id = key(r)?;
                self.sessions.abandon(id, who)?;
            }
            "SendInvitation_V1" => {
                let (id, to) = (key(r)?, players(r)?);
                r.string()?;
                let here = |p: &Uuid| self.players.contains_key(p);
                self.social.invite(&self.sessions, id, who, &to, here, Instant::now())?;
            }
            "AcceptInvitation_V1" | "DeclineInvitation_V1" => {
                let (id, by) = invitation(r)?;
                self.social.answer(id, by, who, method == "AcceptInvitation_V1")?;
            }
            "CancelInvitation_V1" => {
                let (id, to) = invitation(r)?;
                self.social.cancel(id, who, to)?;
            }
            _ => return Err(Failure::Code(result::NOT_IMPLEMENTED)),
        }
        Ok(w)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn addresses_for_the_others() {
        let own = |a: &str| vec![format!("prudp:/address={a};port=9000;peerGUID=7;type=2")];
        let sent = |a: &str| vec![format!("prudp:/address={a};port=9000;peerGUID=7;punchGUID=;type=2")];
        let seen = |a: &str, from: &str| reachable(sent(a), from.parse().unwrap());
        assert_eq!(seen("192.168.1.5", "203.0.113.9"), own("203.0.113.9"));
        assert_eq!(seen("10.0.0.5", "127.0.0.1"), own("10.0.0.5"), "the server on the player's own machine");
        assert_eq!(seen("240.0.0.5", "203.0.113.9"), own("240.0.0.5"), "a game address");
        assert!(reachable(vec!["nonsense".into()], "10.0.0.5".parse().unwrap()).is_empty());
    }
}
