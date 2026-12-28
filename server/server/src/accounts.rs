//! Accounts, in SQLite. Passwords are kept as Argon2id hashes only.

use crate::seal::{self, Key};
use argon2::password_hash::{PasswordHash, PasswordHasher, PasswordVerifier, SaltString};
use argon2::Argon2;
use rdv::wire::Uuid;
use rusqlite::{params, Connection, OptionalExtension};
use std::fmt;
use std::path::Path;

pub const LONGEST_NAME: usize = 32;
pub const SHORTEST_PASSWORD: usize = 8;
pub const LONGEST_PASSWORD: usize = 128;

#[derive(Debug)]
pub enum Error {
    /// Why a name or password can't be used, or that the name is taken
    Refused(&'static str),
    Database(rusqlite::Error),
    Other(String),
}

impl fmt::Display for Error {
    fn fmt(&self, f: &mut fmt::Formatter) -> fmt::Result {
        match self {
            Error::Refused(why) => f.write_str(why),
            Error::Database(e) => write!(f, "database: {e}"),
            Error::Other(e) => f.write_str(e),
        }
    }
}

impl std::error::Error for Error {}

impl From<rusqlite::Error> for Error {
    fn from(e: rusqlite::Error) -> Self {
        Error::Database(e)
    }
}

#[derive(Clone, Debug, PartialEq, Eq)]
pub struct Account {
    pub id: Uuid,
    pub name: String,
}

pub struct Accounts {
    db: Connection,
    /// verified against when there is no such account, so that an answer takes as long either way
    decoy: String,
}

fn random<const N: usize>() -> Result<[u8; N], Error> {
    let mut bytes = [0; N];
    getrandom::getrandom(&mut bytes).map_err(|e| Error::Other(e.to_string()))?;
    Ok(bytes)
}

fn hash(password: &str) -> Result<String, Error> {
    let salt = SaltString::encode_b64(&random::<16>()?).map_err(|e| Error::Other(e.to_string()))?;
    let hash = Argon2::default().hash_password(password.as_bytes(), &salt).map_err(|e| Error::Other(e.to_string()))?;
    Ok(hash.to_string())
}

pub fn check_name(name: &str) -> Result<(), Error> {
    if name.is_empty() || name.len() > LONGEST_NAME {
        return Err(Error::Refused("a name has 1 to 32 characters"));
    }
    if !name.bytes().all(|b| b.is_ascii_alphanumeric() || b"_-.".contains(&b)) {
        return Err(Error::Refused("a name has only letters, digits, _, - and ."));
    }
    Ok(())
}

fn check_password(password: &str) -> Result<(), Error> {
    if !(SHORTEST_PASSWORD..=LONGEST_PASSWORD).contains(&password.len()) {
        return Err(Error::Refused("a password has 8 to 128 characters"));
    }
    Ok(())
}

impl Accounts {
    pub fn open(path: &Path) -> Result<Accounts, Error> {
        Self::with(Connection::open(path)?)
    }

    pub fn in_memory() -> Result<Accounts, Error> {
        Self::with(Connection::open_in_memory()?)
    }

    fn with(db: Connection) -> Result<Accounts, Error> {
        db.busy_timeout(std::time::Duration::from_secs(5))?;
        db.execute_batch(
            "PRAGMA journal_mode = WAL;
             CREATE TABLE IF NOT EXISTS account (
                 id BLOB PRIMARY KEY CHECK (length(id) = 16),
                 name TEXT NOT NULL UNIQUE COLLATE NOCASE,
                 password TEXT NOT NULL,
                 created INTEGER NOT NULL DEFAULT (unixepoch())
             ) STRICT;
             CREATE TABLE IF NOT EXISTS server_key (
                 only INTEGER PRIMARY KEY CHECK (only = 1),
                 private BLOB NOT NULL CHECK (length(private) = 32),
                 public BLOB NOT NULL CHECK (length(public) = 32)
             ) STRICT;",
        )?;
        Ok(Accounts { db, decoy: hash("no such account")? })
    }

    /// The server's private and public key: made at the first start and kept, because the players have the public one in their settings.
    pub fn server_key(&self) -> Result<(Key, Key), Error> {
        let (private, public) = seal::new_key().map_err(|e| Error::Other(e.to_string()))?;
        self.db.execute(
            "INSERT INTO server_key (only, private, public) VALUES (1, ?1, ?2) ON CONFLICT DO NOTHING",
            params![private, public],
        )?;
        Ok(self.db.query_row("SELECT private, public FROM server_key", [], |r| Ok((r.get(0)?, r.get(1)?)))?)
    }

    pub fn create(&self, name: &str, password: &str) -> Result<Account, Error> {
        check_name(name)?;
        check_password(password)?;
        let id = Uuid(random()?);
        let made = self.db.execute(
            "INSERT INTO account (id, name, password) VALUES (?1, ?2, ?3) ON CONFLICT DO NOTHING",
            params![id.0, name, hash(password)?],
        )?;
        if made == 0 {
            return Err(Error::Refused("that name is taken"));
        }
        Ok(Account { id, name: name.to_owned() })
    }

    /// The account, if the name and password are right. Slow on purpose.
    pub fn verify(&self, name: &str, password: &str) -> Result<Option<Account>, Error> {
        let row: Option<([u8; 16], String, String)> = self
            .db
            .query_row("SELECT id, name, password FROM account WHERE name = ?1", [name], |r| {
                Ok((r.get(0)?, r.get(1)?, r.get(2)?))
            })
            .optional()?;
        let stored = row.as_ref().map_or(&self.decoy, |r| &r.2);
        let parsed = PasswordHash::new(stored).map_err(|e| Error::Other(e.to_string()))?;
        let right = password.len() <= LONGEST_PASSWORD
            && Argon2::default().verify_password(password.as_bytes(), &parsed).is_ok();
        Ok(row.filter(|_| right).map(|(id, name, _)| Account { id: Uuid(id), name }))
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_key_stays() {
        let a = Accounts::in_memory().unwrap();
        let key = a.server_key().unwrap();
        assert_eq!(a.server_key().unwrap(), key);
        assert_ne!(key.0, key.1);
    }

    #[test]
    fn create_and_verify() {
        let a = Accounts::in_memory().unwrap();
        let made = a.create("Ajay", "correct horse").unwrap();
        assert_eq!(a.verify("ajay", "correct horse").unwrap(), Some(made));
        assert_eq!(a.verify("Ajay", "wrong horse").unwrap(), None);
        assert_eq!(a.verify("Pagan", "no such account").unwrap(), None);
        assert!(matches!(a.create("AJAY", "another one"), Err(Error::Refused(_))));
        for (name, password) in [("", "long enough"), ("a b", "long enough"), ("Amita", "short")] {
            assert!(matches!(a.create(name, password), Err(Error::Refused(_))), "{name} {password}");
        }
        let stored: String = a.db.query_row("SELECT password FROM account", [], |r| r.get(0)).unwrap();
        assert!(stored.starts_with("$argon2id$") && !stored.contains("horse"));
    }
}
