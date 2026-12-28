use fc4_server::accounts::Accounts;
use fc4_server::host::{Host, Settings};
use fc4_server::seal;
use std::error::Error;
use std::net::{SocketAddr, UdpSocket};
use std::path::PathBuf;
use std::sync::atomic::AtomicBool;

const HELP: &str = "\
A game server for people who have Far Cry 4, with its own accounts. It is not Ubisoft's and doesn't replace buying the game.

    fc4-server [options]                       run the server
    fc4-server [options] add-account <name>    make an account; the password is the first line of the standard input

    --bind <address:port>   where to listen (127.0.0.1:21000; 0.0.0.0:21000 lets other machines in)
    --data <file>           the accounts (fc4-server.db)
    --access-key <word>     must be the same in the players' settings (fc4-community)
    --new-accounts          a login with an unknown name makes an account of it
    --log-calls             print each call of a logged in player, the result code of its answer and its arguments

Each player's Saved/fc4_online.ini needs the address, the key that is printed at the start, and a name and password. The key is no
secret, but it must reach the players as it is: whoever can change it can pass for this server. It is made at the first start
and kept in the accounts' file, so keep that file private and don't lose it.

All between a game and the server is encrypted, the password too, and passwords are stored hashed. What the games send each other is
not encrypted.";

struct Options {
    bind: SocketAddr,
    data: PathBuf,
    access_key: String,
    new_accounts: bool,
    log_calls: bool,
    command: Vec<String>,
}

fn options(mut args: impl Iterator<Item = String>) -> Result<Options, Box<dyn Error>> {
    let mut o = Options {
        bind: "127.0.0.1:21000".parse()?,
        data: "fc4-server.db".into(),
        access_key: "fc4-community".into(),
        new_accounts: false,
        log_calls: false,
        command: vec![],
    };
    while let Some(arg) = args.next() {
        let mut value = || args.next().ok_or(format!("{arg} needs a value"));
        match arg.as_str() {
            "--bind" => o.bind = value()?.parse()?,
            "--data" => o.data = value()?.into(),
            "--access-key" => o.access_key = value()?,
            "--new-accounts" => o.new_accounts = true,
            "--log-calls" => o.log_calls = true,
            "--help" | "-h" => {
                println!("{HELP}");
                std::process::exit(0);
            }
            a if a.starts_with('-') => return Err(format!("unknown option {a}; see --help").into()),
            _ => o.command.push(arg),
        }
    }
    Ok(o)
}

fn main() -> Result<(), Box<dyn Error>> {
    let o = options(std::env::args().skip(1))?;
    let accounts = Accounts::open(&o.data)?;
    match o.command.iter().map(String::as_str).collect::<Vec<_>>()[..] {
        [] => {}
        ["add-account", name] => {
            let mut password = String::new();
            std::io::stdin().read_line(&mut password)?;
            accounts.create(name, password.trim_end_matches(['\r', '\n']))?;
            println!("made the account {name}");
            return Ok(());
        }
        _ => return Err("see --help".into()),
    }
    let socket = UdpSocket::bind(o.bind)?;
    let (private_key, public_key) = accounts.server_key()?;
    println!("listening on {}", socket.local_addr()?);
    println!("key={}", seal::hex(&public_key));
    let settings = Settings { access_key: o.access_key, new_accounts: o.new_accounts, log_calls: o.log_calls, private_key };
    Host::new(socket, accounts, settings)?.run(&AtomicBool::new(false))?;
    Ok(())
}
