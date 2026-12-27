//! Game sessions: private matches, matchmaking and co-op are all of these, told apart by their properties.

use rdv::wire::{Property, Uuid};
use std::collections::{BTreeMap, HashMap};

/// The game's session properties (`CSessionRdVUtils`, `CGameMatchmakingProvider_RdV`).
pub mod property {
    pub const MAX_PUBLIC: u32 = 3;
    pub const MAX_PRIVATE: u32 = 4;
    pub const FILLED_PUBLIC: u32 = 5;
    pub const FILLED_PRIVATE: u32 = 6;
    pub const IN_PROGRESS: u32 = 0x67;
    /// [`COOP`], or one of the menu's
    pub const PLAYLIST: u32 = 0x8c;
    /// 0 in a search: any. 4 Outpost, 7 Propaganda; [`PARTY`]
    pub const MODE: u32 = 0x78;
    pub const LOWEST_LEVEL: u32 = 0x90;
    pub const HIGHEST_LEVEL: u32 = 0x91;
    pub const LEVEL: u32 = 0x92;
    pub const GROUP_FLAGS: u32 = 0x93;
}
use property::*;

/// The mode of a party, which isn't a match and is only found by who asks for one.
pub const PARTY: u32 = 3;

/// The playlist of a campaign that is open to a second player.
pub const COOP: u32 = -8i32 as u32;

/// The game's only session type.
pub const GAME_SESSION: u32 = 1;
const MOST_PLAYERS: u32 = 32;
const MOST_SESSIONS: usize = 4096;
const MOST_OF_ONE_HOST: usize = 4;
pub const MOST_FOUND: usize = 50;
pub const MOST_PROPERTIES: usize = 64;

#[derive(Clone, Copy, Debug, PartialEq, Eq)]
pub enum Refusal {
    NoSuchSession,
    NotHost,
    AlreadyIn,
    NotIn,
    Full,
    NoSuchInvitation,
    Invalid,
}

#[derive(Clone, Debug)]
pub struct Session {
    pub host: Uuid,
    properties: BTreeMap<u32, u32>,
    public: Vec<Uuid>,
    private: Vec<Uuid>,
}

impl Session {
    pub fn properties(&self) -> Vec<Property> {
        let mut all = self.properties.clone();
        all.insert(FILLED_PUBLIC, self.public.len() as u32);
        all.insert(FILLED_PRIVATE, self.private.len() as u32);
        all.into_iter().map(|(id, value)| Property { id, value }).collect()
    }

    pub fn participants(&self) -> impl Iterator<Item = Uuid> + '_ {
        self.public.iter().chain(&self.private).copied()
    }

    pub fn has(&self, player: Uuid) -> bool {
        self.participants().any(|p| p == player)
    }

    fn slots(&self, id: u32) -> usize {
        self.properties.get(&id).copied().unwrap_or(0).min(MOST_PLAYERS) as usize
    }

    fn set(&mut self, properties: &[Property]) {
        for p in properties.iter().filter(|p| ![FILLED_PUBLIC, FILLED_PRIVATE].contains(&p.id)) {
            self.properties.insert(p.id, p.value);
        }
    }

    fn remove(&mut self, player: Uuid) -> bool {
        let before = self.public.len() + self.private.len();
        self.public.retain(|p| *p != player);
        self.private.retain(|p| *p != player);
        before != self.public.len() + self.private.len()
    }

    /// Everything the search names must be equal, but for the levels, which are a range, and the numbers of slots and
    /// the flags, which describe the searcher. Ubisoft's server ran scripts chosen by the query's number; these rules
    /// are ours.
    fn matches(&self, wanted: &[Property]) -> bool {
        let mine = |id| self.properties.get(&id).copied();
        self.public.len() < self.slots(MAX_PUBLIC)
            && wanted.iter().all(|p| match p.id {
                MAX_PUBLIC | MAX_PRIVATE | FILLED_PUBLIC | FILLED_PRIVATE | GROUP_FLAGS => true,
                LOWEST_LEVEL => mine(LEVEL).is_none_or(|level| level >= p.value),
                HIGHEST_LEVEL => mine(LEVEL).is_none_or(|level| level <= p.value),
                IN_PROGRESS if mine(PLAYLIST) == Some(COOP) => true, // a campaign always is, and the main menu asks for 0
                MODE if p.value == 0 => mine(MODE) != Some(PARTY),
                id => mine(id) == Some(p.value),
            })
    }
}

#[derive(Default)]
pub struct Sessions {
    all: HashMap<u32, Session>,
    last: u32,
}

impl Sessions {
    pub fn get(&self, id: u32) -> Option<&Session> {
        self.all.get(&id)
    }

    pub fn create(&mut self, host: Uuid, properties: &[Property]) -> Result<u32, Refusal> {
        if self.all.len() >= MOST_SESSIONS || self.all.values().filter(|s| s.host == host).count() >= MOST_OF_ONE_HOST {
            return Err(Refusal::Full);
        }
        let mut session = Session { host, properties: BTreeMap::new(), public: vec![], private: vec![] };
        session.set(properties);
        loop {
            self.last = self.last.wrapping_add(1).max(1);
            if !self.all.contains_key(&self.last) {
                self.all.insert(self.last, session);
                return Ok(self.last);
            }
        }
    }

    pub fn update(&mut self, id: u32, by: Uuid, properties: &[Property]) -> Result<(), Refusal> {
        let session = self.all.get_mut(&id).ok_or(Refusal::NoSuchSession)?;
        if session.host != by {
            return Err(Refusal::NotHost);
        }
        session.set(properties);
        if session.properties.len() > MOST_PROPERTIES {
            self.all.remove(&id);
            return Err(Refusal::Invalid);
        }
        Ok(())
    }

    /// What `by` is in already isn't found: a player in the campaign has a session of their own while looking for
    /// another's, and the game would wait ten seconds for an answer to its ping from itself.
    pub fn search(&self, by: Uuid, wanted: &[Property]) -> Vec<u32> {
        let others = self.all.iter().filter(|(_, s)| s.host != by && !s.has(by));
        let mut found: Vec<u32> = others.filter(|(_, s)| s.matches(wanted)).map(|(id, _)| *id).collect();
        found.sort_unstable();
        found.truncate(MOST_FOUND);
        found
    }

    /// The host may add anyone, others only themselves. All are added or none.
    pub fn add(&mut self, id: u32, by: Uuid, public: &[Uuid], private: &[Uuid]) -> Result<(), Refusal> {
        let session = self.all.get_mut(&id).ok_or(Refusal::NoSuchSession)?;
        let new = || private.iter().chain(public);
        if session.host != by && new().any(|p| *p != by) {
            return Err(Refusal::NotHost);
        }
        if new().enumerate().any(|(i, p)| session.has(*p) || new().take(i).any(|q| q == p)) {
            return Err(Refusal::AlreadyIn);
        }
        if session.private.len() + private.len() > session.slots(MAX_PRIVATE)
            || session.public.len() + public.len() > session.slots(MAX_PUBLIC)
        {
            return Err(Refusal::Full);
        }
        session.private.extend(private);
        session.public.extend(public);
        Ok(())
    }

    pub fn remove(&mut self, id: u32, by: Uuid, players: &[Uuid]) -> Result<(), Refusal> {
        let session = self.all.get_mut(&id).ok_or(Refusal::NoSuchSession)?;
        if session.host != by && players.iter().any(|p| *p != by) {
            return Err(Refusal::NotHost);
        }
        let mut any = false;
        for player in players {
            any |= session.remove(*player);
        }
        if any { Ok(()) } else { Err(Refusal::NotIn) }
    }

    /// `player` leaves. A session whose host leaves goes to its next player, or ends without one.
    pub fn abandon(&mut self, id: u32, player: Uuid) -> Result<(), Refusal> {
        let session = self.all.get_mut(&id).ok_or(Refusal::NoSuchSession)?;
        let was_in = session.remove(player);
        if session.host == player {
            let next = session.participants().next();
            match next {
                Some(next) => session.host = next,
                None => {
                    self.all.remove(&id);
                }
            }
        } else if !was_in {
            return Err(Refusal::NotIn);
        }
        Ok(())
    }

    /// `player` is gone from the server.
    pub fn forget(&mut self, player: Uuid) {
        let mine: Vec<u32> =
            self.all.iter().filter(|(_, s)| s.host == player || s.has(player)).map(|(id, _)| *id).collect();
        for id in mine {
            let _ = self.abandon(id, player);
        }
    }

    pub fn with(&self, players: &[Uuid]) -> Vec<u32> {
        let mut found: Vec<u32> =
            self.all.iter().filter(|(_, s)| players.iter().any(|p| s.has(*p))).map(|(id, _)| *id).collect();
        found.sort_unstable();
        found.truncate(MOST_FOUND);
        found
    }

    /// The match or campaign that `player` is in, for their friends. Not a party: it is no place to play.
    pub fn playing_in(&self, player: Uuid) -> Option<u32> {
        let theirs = self.all.iter().filter(|(_, s)| s.has(player) && s.properties.get(&MODE) != Some(&PARTY));
        theirs.map(|(id, _)| *id).max()
    }

    pub fn len(&self) -> usize {
        self.all.len()
    }

    pub fn is_empty(&self) -> bool {
        self.all.is_empty()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    const HOST: Uuid = Uuid([1; 16]);
    const GUEST: Uuid = Uuid([2; 16]);
    const OTHER: Uuid = Uuid([3; 16]);

    fn p(id: u32, value: u32) -> Property {
        Property { id, value }
    }

    #[test]
    fn a_match_from_start_to_end() {
        let mut s = Sessions::default();
        let id = s.create(HOST, &[p(MAX_PUBLIC, 1), p(MAX_PRIVATE, 1), p(0x7c, 99), p(FILLED_PUBLIC, 9)]).unwrap();
        assert_eq!(s.search(OTHER, &[p(0x7c, 99)]), [id]);
        assert!(s.search(OTHER, &[p(0x7c, 98)]).is_empty(), "another version of the game");
        s.add(id, HOST, &[], &[HOST]).unwrap();
        assert_eq!(s.add(id, GUEST, &[OTHER], &[]), Err(Refusal::NotHost));
        s.add(id, GUEST, &[GUEST], &[]).unwrap();
        assert_eq!(s.add(id, GUEST, &[GUEST], &[]), Err(Refusal::AlreadyIn));
        assert_eq!(s.add(id, OTHER, &[OTHER], &[]), Err(Refusal::Full));
        assert!(s.search(OTHER, &[]).is_empty(), "a full match isn't found");
        let filled: Vec<_> = s.get(id).unwrap().properties().into_iter().filter(|p| p.id == 5 || p.id == 6).collect();
        assert_eq!(filled, [p(5, 1), p(6, 1)]);
        assert_eq!(s.update(id, GUEST, &[]), Err(Refusal::NotHost));
        s.abandon(id, HOST).unwrap();
        assert_eq!(s.get(id).unwrap().host, GUEST);
        s.forget(GUEST);
        assert!(s.is_empty());
    }

    #[test]
    fn levels_are_a_range() {
        let mut s = Sessions::default();
        let id = s.create(HOST, &[p(MAX_PUBLIC, 4), p(LEVEL, 10)]).unwrap();
        assert_eq!(s.search(OTHER, &[p(LOWEST_LEVEL, 5), p(HIGHEST_LEVEL, 10)]), [id]);
        assert!(s.search(OTHER, &[p(LOWEST_LEVEL, 11)]).is_empty());
    }

    #[test]
    fn own_sessions_are_not_found() {
        let mut s = Sessions::default();
        let mine = s.create(HOST, &[p(MAX_PUBLIC, 2)]).unwrap();
        let theirs = s.create(GUEST, &[p(MAX_PUBLIC, 3)]).unwrap();
        assert_eq!(s.search(HOST, &[]), [theirs]);
        assert_eq!(s.search(OTHER, &[]), [mine, theirs]);
        s.add(theirs, HOST, &[HOST], &[]).unwrap();
        assert!(s.search(HOST, &[]).is_empty(), "already in it");
    }

    #[test]
    fn a_campaign_is_found_from_the_main_menu() {
        let mut s = Sessions::default();
        let coop = s.create(HOST, &[p(MAX_PUBLIC, 2), p(PLAYLIST, COOP), p(IN_PROGRESS, 1)]).unwrap();
        s.create(HOST, &[p(MAX_PUBLIC, 2), p(PLAYLIST, 5), p(IN_PROGRESS, 1)]).unwrap();
        assert_eq!(s.search(GUEST, &[p(PLAYLIST, COOP), p(IN_PROGRESS, 0)]), [coop]);
        assert!(s.search(GUEST, &[p(PLAYLIST, 5), p(IN_PROGRESS, 0)]).is_empty());
    }

    #[test]
    fn any_mode() {
        let mut s = Sessions::default();
        let outpost = s.create(HOST, &[p(MAX_PUBLIC, 4), p(MODE, 4)]).unwrap();
        let party = s.create(HOST, &[p(MAX_PUBLIC, 4), p(MODE, PARTY)]).unwrap();
        assert_eq!(s.search(OTHER, &[p(MODE, 0)]), [outpost], "any match, but not somebody's party");
        assert_eq!(s.search(OTHER, &[p(MODE, PARTY)]), [party]);
        s.add(party, HOST, &[HOST], &[]).unwrap();
        assert_eq!(s.playing_in(HOST), None, "only in the party");
        s.add(outpost, HOST, &[HOST], &[]).unwrap();
        assert_eq!(s.playing_in(HOST), Some(outpost));
        assert!(s.search(OTHER, &[p(MODE, 7)]).is_empty());
    }
}
