//! A game server for people who have Far Cry 4. It has its own accounts, takes no Uplay or Steam credentials of any
//! kind, and says nothing about who owns what: a client that asks for privileges, rewards or downloadable content gets
//! "not implemented" (docs/online.md).

#![forbid(unsafe_code)]

pub mod accounts;
pub mod host;
pub mod seal;
pub mod services;
pub mod sessions;
pub mod social;
pub mod tunnel;
