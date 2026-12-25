//! What each call does. A service that isn't here, or a method, is answered with "not implemented", and a call before
//! the login with "access denied".

use crate::accounts::Account;
use crate::sessions::{Refusal, Session, Sessions, GAME_SESSION, MOST_PROPERTIES};
use rdv::call::{self, result, Request};
use rdv::wire::{Malformed, Property, Reader, Uuid, Writer};
use std::collections::HashMap;
use std::net::{IpAddr, SocketAddr};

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
}

#[derive(Default)]
pub struct Services {
    pub sessions: Sessions,
    /// by account; one connection each
    pub players: HashMap<Uuid, Player>,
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
            Refusal::Invalid => result::INVALID_ARGUMENT,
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

/// The addresses of a player's game for the others. The game names one of its machine's, as public (bit 2 of `type`), but
/// can't know which one others reach: it may be the loopback, or that of a network nobody else is in. What the login
/// came from is right for all who reach the server the same way, so that becomes the public one, and the game's own
/// the local one (`CSessionInfo_RdV::SetStationURLs`, 1805A4A40, tells them apart by that bit). The port stays the game's.
fn reachable(urls: Vec<String>, seen: IpAddr) -> Vec<String> {
    let mut all = vec![];
    for url in urls {
        let Some((scheme, parameters)) = url.split_once(":/") else { continue };
        // The client reads an empty value as if the next parameter were part of it. Without a punch client `punchGUID` is
        // empty, and `type` follows it.
        let parameters = parameters.split(';').filter(|p| !p.ends_with('=')).collect::<Vec<_>>().join(";");
        let set = |name: &str, value: &str| {
            let changed = parameters.split(';').map(|p| match p.split_once('=') {
                Some((n, _)) if n == name => format!("{n}={value}"),
                _ => p.to_string(),
            });
            changed.collect::<Vec<_>>().join(";")
        };
        let own = parameters.split(';').find_map(|p| p.strip_prefix("address=")).and_then(|a| a.parse::<IpAddr>().ok());
        if seen.is_loopback() || own == Some(seen) {
            all.push(format!("{scheme}:/{parameters}"));
            continue;
        }
        if own.is_some_and(|a| !a.is_loopback() && !a.is_unspecified()) {
            all.push(format!("{scheme}:/{}", set("type", "0")));
        }
        all.push(format!("{scheme}:/{}", set("address", &seen.to_string())));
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

    pub fn left(&mut self, player: Uuid) {
        self.players.remove(&player);
        self.sessions.forget(player);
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
                let found = if kind == GAME_SESSION { self.sessions.search(&wanted) } else { vec![] };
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
                if let Some(player) = self.players.get_mut(&who) {
                    player.urls = reachable(urls, from);
                }
            }
            "AbandonSession_V1" => {
                let id = key(r)?;
                self.sessions.abandon(id, who)?;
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
        assert_eq!(seen("127.0.0.1", "10.0.0.5"), own("10.0.0.5"), "a loopback address is of use to nobody");
        assert_eq!(seen("10.0.0.5", "10.0.0.5"), own("10.0.0.5"));
        assert_eq!(seen("10.0.0.5", "127.0.0.1"), own("10.0.0.5"), "the server on the player's own machine");
        let both = seen("192.168.1.5", "203.0.113.9");
        assert_eq!(both, ["prudp:/address=192.168.1.5;port=9000;peerGUID=7;type=0", &own("203.0.113.9")[0]]);
        assert!(reachable(vec!["nonsense".into()], "10.0.0.5".parse().unwrap()).is_empty());
    }
}
