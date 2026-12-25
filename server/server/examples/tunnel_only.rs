//! The part of the server that brings games together, without accounts: everybody counts as logged in. For
//! tests/online/nat.py only.
use fc4_server::tunnel::Tunnel;
use std::net::UdpSocket;
use std::time::Instant;

fn main() -> std::io::Result<()> {
    let socket = UdpSocket::bind(std::env::args().nth(1).expect("address:port"))?;
    let (mut tunnel, mut buffer) = (Tunnel::default(), [0; 2048]);
    loop {
        let (n, from) = socket.recv_from(&mut buffer)?;
        let now = Instant::now();
        for (to, message) in tunnel.receive(&buffer[..n], from, |_| true, now) {
            let _ = socket.send_to(&message, to);
        }
        tunnel.tick(now);
    }
}
