//! What each call does. A service that isn't here, or a method, is answered with "not implemented", and a call before
//! the login with "access denied".

use crate::accounts::Account;
use crate::sessions::{Refusal, Session, Sessions, GAME_SESSION, MOST_PROPERTIES};
use rdv::call::{self, result, Request};
use rdv::wire::{Malformed, Property, Reader, Uuid, Writer};
use std::collections::HashMap;
use std::net::SocketAddr;

const AUTHENTICATION: &str = "SimpleAuthenticationProtocol";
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
    /// where to reach the player's game, as it told us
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
                "Register_V1" => self.register(r, peer),
                _ => Err(Failure::Code(result::NOT_IMPLEMENTED)),
            },
            GAME_SESSIONS => self.game_sessions(method, r, who),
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
    fn register(&mut self, r: &mut Reader, peer: SocketAddr) -> Results {
        urls(r)?;
        let mut w = Writer::new();
        w.u32(result::SUCCESS).u32(1);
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

    fn game_sessions(&mut self, method: &str, r: &mut Reader, who: Uuid) -> Results {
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
                let (id, first, second) = (key(r)?, players(r)?, players(r)?);
                self.sessions.add(id, who, &first, &second)?;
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
                    player.urls = urls;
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
