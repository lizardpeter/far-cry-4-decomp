//! Who is on the server, and invitations to a session. Everybody on the server is everybody's friend.
//!
//! Both reach a game as notifications: calls that the server makes (`NotificationProtocol::ProcessNotificationEvent_V1`).
//! Their argument is a player and a text. Invitations are the original's JSON (`CGameInviteProvider_RdV::ProcessNotification`,
//! 180AEA240). The friends are ours, for `enhanced/online/friends.cpp`: `friend <session> <name>`, the session 0 for none,
//! or `gone`, and at the start `nobody`. The original takes only JSON and passes over it.

use crate::sessions::{Refusal, Sessions, GAME_SESSION};
use rdv::call;
use rdv::wire::{Uuid, Writer};
use std::collections::{HashMap, HashSet};
use std::time::{Duration, Instant};

/// The longest list the game asks for.
const MOST_FRIENDS: usize = 255;
/// The most changes that a game is told of at once: it has to keep up, or its connection ends.
const MOST_AT_ONCE: usize = 16;
/// How long somebody has to wait before inviting the same player again.
const BETWEEN_INVITATIONS: Duration = Duration::from_secs(3);

/// The kinds of notification about invitations, `minortype`.
#[derive(Clone, Copy)]
enum Kind {
    Received = 5,
    Accepted = 7,
    Declined = 8,
    Cancelled = 9,
}

#[derive(Clone, PartialEq, Eq)]
pub struct Presence {
    pub name: String,
    /// The match or campaign the player is in, 0 for none.
    pub session: u32,
}

/// What to send to whom.
pub type Notices = Vec<(Uuid, Vec<u8>)>;

#[derive(Default)]
pub struct Social {
    /// (session, who invites, who is invited)
    invitations: HashSet<(u32, Uuid, Uuid)>,
    last: HashMap<(Uuid, Uuid), Instant>,
    /// what each player's game knows of the others
    known: HashMap<Uuid, HashMap<Uuid, Presence>>,
    notices: Notices,
    calls: u32,
}

impl Social {
    fn tell(&mut self, to: Uuid, about: Uuid, text: &str) {
        let mut w = Writer::new();
        w.uuid(&about).string(text);
        self.calls = self.calls.wrapping_add(1);
        let method = "NotificationProtocol::ProcessNotificationEvent_V1";
        let message = call::request("NotificationProtocol", method, self.calls, &["NotificationEvent"], &w.finish());
        self.notices.push((to, message));
    }

    fn tell_invitation(&mut self, kind: Kind, to: Uuid, about: Uuid, session: u32) {
        let kind = kind as u32;
        let text = format!(
            r#"{{"facility":"GameSession","code":3,"params":{{"minortype":{kind},"param2":{session},"param3":{GAME_SESSION},"string":""}}}}"#
        );
        self.tell(to, about, &text);
    }

    /// Players of a session may invite whoever is on the server. An invitation that comes too soon after the last one is
    /// passed over.
    pub fn invite(
        &mut self, sessions: &Sessions, id: u32, by: Uuid, players: &[Uuid], here: impl Fn(&Uuid) -> bool, now: Instant,
    ) -> Result<(), Refusal> {
        let session = sessions.get(id).ok_or(Refusal::NoSuchSession)?;
        if session.host != by && !session.has(by) {
            return Err(Refusal::NotIn);
        }
        for player in players.iter().filter(|p| **p != by && here(p) && !session.has(**p)) {
            let pair = (by, *player);
            if self.last.get(&pair).is_some_and(|t| now.duration_since(*t) < BETWEEN_INVITATIONS) {
                continue;
            }
            self.last.insert(pair, now);
            self.invitations.insert((id, by, *player));
            self.tell_invitation(Kind::Received, *player, by, id);
        }
        Ok(())
    }

    /// `who` accepts or declines what `by` sent.
    pub fn answer(&mut self, id: u32, by: Uuid, who: Uuid, accepted: bool) -> Result<(), Refusal> {
        if !self.invitations.remove(&(id, by, who)) {
            return Err(Refusal::NoSuchInvitation);
        }
        self.tell_invitation(if accepted { Kind::Accepted } else { Kind::Declined }, by, who, id);
        Ok(())
    }

    pub fn cancel(&mut self, id: u32, by: Uuid, player: Uuid) -> Result<(), Refusal> {
        if !self.invitations.remove(&(id, by, player)) {
            return Err(Refusal::NoSuchInvitation);
        }
        self.tell_invitation(Kind::Cancelled, player, by, id);
        Ok(())
    }

    #[cfg(test)]
    fn received(&self, who: Uuid) -> Vec<(u32, Uuid)> {
        self.invitations.iter().filter(|(_, _, to)| *to == who).map(|(id, by, _)| (*id, *by)).collect()
    }

    pub fn left(&mut self, player: Uuid) {
        self.known.remove(&player);
        self.invitations.retain(|(_, by, to)| *by != player && *to != player);
        self.last.retain(|(by, to), _| *by != player && *to != player);
    }

    /// Tells every player what has changed about the others. For every second or so: so a game isn't told of each step of
    /// somebody's way from one session to the next.
    pub fn update(&mut self, players: &HashMap<Uuid, Presence>, sessions: &Sessions) {
        self.invitations.retain(|(id, ..)| sessions.get(*id).is_some());
        for to in players.keys() {
            let mut known = self.known.remove(to).unwrap_or_else(|| {
                self.tell(*to, *to, "nobody"); // what it knew before the connection was lost
                HashMap::new()
            });
            let gone: Vec<Uuid> = known.keys().filter(|p| !players.contains_key(p)).copied().collect();
            let mut left = MOST_AT_ONCE;
            for player in gone.into_iter().take(left) {
                known.remove(&player);
                self.tell(*to, player, "gone");
                left -= 1;
            }
            for (player, presence) in players {
                if left == 0 {
                    break;
                }
                let before = known.get(player);
                if player == to || before == Some(presence) || (before.is_none() && known.len() >= MOST_FRIENDS) {
                    continue;
                }
                known.insert(*player, presence.clone());
                self.tell(*to, *player, &format!("friend {} {}", presence.session, presence.name));
                left -= 1;
            }
            self.known.insert(*to, known);
        }
    }

    pub fn take_notices(&mut self) -> Notices {
        std::mem::take(&mut self.notices)
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use rdv::call::Request;

    const A: Uuid = Uuid([1; 16]);
    const B: Uuid = Uuid([2; 16]);
    const C: Uuid = Uuid([3; 16]);

    fn told(s: &mut Social) -> Vec<(Uuid, Uuid, String)> {
        let mut all: Vec<_> = s
            .take_notices()
            .into_iter()
            .map(|(to, m)| {
                let mut r = Request::parse(&m).unwrap();
                (to, r.arguments.uuid().unwrap(), r.arguments.string().unwrap())
            })
            .collect();
        all.sort_by_key(|(to, about, _)| (to.0, about.0));
        all
    }

    #[test]
    fn friends_come_change_and_go() {
        let (mut s, none) = (Social::default(), Sessions::default());
        let p = |name: &str, session| Presence { name: name.into(), session };
        let mut players = HashMap::from([(A, p("Ajay", 0)), (B, p("Amita", 7))]);
        s.update(&players, &none);
        let first = [(A, A, "nobody"), (A, B, "friend 7 Amita"), (B, A, "friend 0 Ajay"), (B, B, "nobody")];
        assert_eq!(told(&mut s), first.map(|(to, about, text)| (to, about, text.to_string())));
        s.update(&players, &none);
        assert!(told(&mut s).is_empty(), "nothing new");
        players.insert(A, p("Ajay", 9));
        s.update(&players, &none);
        assert_eq!(told(&mut s), [(B, A, "friend 9 Ajay".into())]);
        players.remove(&B);
        s.left(B);
        s.update(&players, &none);
        assert_eq!(told(&mut s), [(A, B, "gone".into())]);
    }

    #[test]
    fn many_at_once_come_little_by_little() {
        let (mut s, none) = (Social::default(), Sessions::default());
        let id = |i: u16| Uuid([i.to_le_bytes(); 8].concat().try_into().unwrap());
        let players: HashMap<_, _> = (0..400).map(|i| (id(i), Presence { name: format!("p{i}"), session: 0 })).collect();
        let mut seen = HashSet::new();
        for _ in 0..40 {
            s.update(&players, &none);
            let mine: Vec<_> = told(&mut s).into_iter().filter(|(to, about, _)| *to == id(0) && about != to).collect();
            assert!(mine.len() <= MOST_AT_ONCE);
            seen.extend(mine.into_iter().map(|(_, about, _)| about));
        }
        assert_eq!(seen.len(), MOST_FRIENDS);
    }

    #[test]
    fn invitations() {
        let (mut s, mut sessions, start) = (Social::default(), Sessions::default(), Instant::now());
        let id = sessions.create(A, &[]).unwrap();
        let here = |p: &Uuid| *p != C;
        assert_eq!(s.invite(&sessions, id, B, &[A], here, start), Err(Refusal::NotIn));
        assert_eq!(s.invite(&sessions, id + 1, A, &[B], here, start), Err(Refusal::NoSuchSession));
        s.invite(&sessions, id, A, &[A, B, C], here, start).unwrap();
        s.invite(&sessions, id, A, &[B], here, start).unwrap();
        let sent = told(&mut s);
        assert_eq!(sent.len(), 1, "neither to oneself, nor to who isn't here, nor again at once");
        assert_eq!((sent[0].0, sent[0].1), (B, A));
        assert!(sent[0].2.contains(&format!(r#""minortype":5,"param2":{id},"#)), "{}", sent[0].2);
        assert_eq!(s.received(B), [(id, A)]);
        assert_eq!(s.answer(id, A, C, true), Err(Refusal::NoSuchInvitation));
        s.answer(id, A, B, true).unwrap();
        assert!(told(&mut s)[0].2.contains(r#""minortype":7"#));
        assert_eq!(s.answer(id, A, B, true), Err(Refusal::NoSuchInvitation), "only once");
        s.invite(&sessions, id, A, &[B], here, start + BETWEEN_INVITATIONS).unwrap();
        s.cancel(id, A, B).unwrap();
        assert!(told(&mut s)[1].2.contains(r#""minortype":9"#));
        s.invite(&sessions, id, A, &[B], here, start + 2 * BETWEEN_INVITATIONS).unwrap();
        sessions.forget(A);
        s.update(&HashMap::new(), &sessions);
        assert!(s.received(B).is_empty(), "the session has ended");
    }
}
