//! What Far Cry 4's RendezVous client puts on the wire, from the reconstruction of its own code (docs/online.md):
//! [`packet`] and [`cipher`] are one datagram's packets, [`endpoint`] is a connection with its reliable stream,
//! [`wire`] is the basic types, [`call`] is a call and its answer.
//!
//! Everything read here comes from the network. Nothing in this crate panics on any input, and every length is checked
//! against what is there before memory is taken for it.

#![forbid(unsafe_code)]

pub mod call;
pub mod cipher;
pub mod endpoint;
pub mod packet;
pub mod wire;
