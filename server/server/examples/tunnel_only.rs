//! The part of the server that brings games together, without accounts: everybody counts as logged in. For
//! tests/online/nat.py only, which gives it 64 digits: its private key.
use fc4_server::seal::{Seals, Taken};
use fc4_server::tunnel::{self, Tunnel};
use std::net::UdpSocket;
use std::time::Instant;

fn main() -> std::io::Result<()> {
    let mut arguments = std::env::args().skip(1);
    let socket = UdpSocket::bind(arguments.next().expect("address:port"))?;
    let digits = arguments.next().expect("a key");
    let key = std::array::from_fn(|i| u8::from_str_radix(&digits[2 * i..2 * i + 2], 16).expect("hexadecimal"));
    let (mut tunnel, mut seals, mut buffer) = (Tunnel::default(), Seals::new(key), [0; 2048]);
    loop {
        let (n, from) = socket.recv_from(&mut buffer)?;
        let now = Instant::now();
        if buffer[..n].starts_with(tunnel::MAGIC) {
            if let Some((to, message)) = tunnel.relay(&buffer[..n], from, |_| true, now) {
                let _ = socket.send_to(&message, to);
            }
            continue;
        }
        match seals.take(&buffer[..n], from, now) {
            Taken::Nothing => {}
            Taken::Answer(answer) => {
                let _ = socket.send_to(&answer, from);
            }
            Taken::Data(id, data) => {
                for (to, message) in tunnel.receive_sealed(&data, id, from, |_| true, now) {
                    if let Some((address, sealed)) = seals.protect(to, &message) {
                        let _ = socket.send_to(&sealed, address);
                    }
                }
            }
        }
        tunnel.tick(now);
        seals.tick(now);
    }
}
