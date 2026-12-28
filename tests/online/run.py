#!/usr/bin/env python3
"""The original game's RendezVous client against the real server process: logins and a private match.

    (cd server && cargo build) && python3 tools/build_enhanced.py && python3 tests/online/run.py

The client is the original's machine code with patches P0090 to P0092 and P0174, in the emulator, with real UDP sockets on
127.0.0.1. Nothing of the game above CRendezVousClientImpl runs, no player connects to another, and this isn't the game
on Windows: see docs/online.md for what that leaves untested."""
import argparse
import subprocess
import tempfile
from pathlib import Path

from originalclient import ROOT, CallFailed, GameClient

SUCCESS, FAILURE = 2, 3
DONE = (SUCCESS, 0x10001)
INVALID_PASSWORD = 0x80030065
NO_SUCH_SESSION, HOST_REQUIRED, NOT_IN, ALREADY_IN = 0x80120003, 0x80120005, 0x8012000A, 0x8012000B
PUBLIC, PRIVATE, VERSION, MODE, PARTY = 3, 4, 0x7C, 0x78, 3
PLAYERS = {"Ajay": "correct horse", "Amita": "battery staple"}


class Server:
    def __init__(self, folder):
        exe = next((p for p in (ROOT / "server/target/debug/fc4-server", ROOT / "server/target/debug/fc4-server.exe")
                    if p.exists()), None)
        if not exe:
            raise SystemExit("build the server first: cd server && cargo build")
        command = [exe, "--data", folder / "accounts.db", "--access-key", "the-key-of-this-test"]
        for name, password in PLAYERS.items():
            subprocess.run([*command, "add-account", name], input=password.encode() + b"\n", check=True, capture_output=True)
        self.process = subprocess.Popen([*command, "--bind", "127.0.0.1:0"], stdout=subprocess.PIPE, text=True)
        self.port = int(self.process.stdout.readline().rsplit(":", 1)[1])
        self.key = self.process.stdout.readline().strip().removeprefix("key=")

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.process.terminate()
        self.process.wait()


def client(server, name, password=None, key="the-key-of-this-test", server_key=None):
    c = GameClient(online={("server", "address"): "127.0.0.1", ("server", "port"): str(server.port), ("server", "access_key"): key,
                           ("server", "key"): server_key or server.key,
                           ("player", "name"): name, ("player", "password"): password or PLAYERS[name]})
    c.start()
    c.services(0x3FFF)  # what the game asks for
    return c


def refused(server):
    c = client(server, "Ajay", "wrong")
    assert c.login() == (FAILURE, INVALID_PASSWORD), "a wrong password"
    assert not c.connected()
    c = client(server, "Nobody", "correct horse")
    assert c.login() == (FAILURE, INVALID_PASSWORD), "an unknown name"


def private_match(server):
    host, guest = client(server, "Ajay"), client(server, "Amita")
    assert host.login() == DONE and guest.login() == DONE and host.connected() and guest.connected()
    a, b = host.player(), guest.player()
    assert a != b and any(a) and any(b)

    url = "prudp:/address=127.0.0.1;port=9200;sid=15;type=2"
    assert host.register_urls([url]) == DONE
    match = {PUBLIC: 4, PRIVATE: 2, VERSION: 1234, MODE: PARTY}
    result, session = host.create_session(match)
    assert result == DONE and session
    assert host.add_participants(session, private=[a]) == DONE

    result, found = guest.search_sessions({VERSION: 1234, MODE: PARTY})
    assert result == DONE and len(found) == 1, found
    assert (found[0]["id"], found[0]["host"]) == (session, a) and "address=127.0.0.1" in found[0]["urls"][0], found
    assert match.items() <= found[0]["properties"].items()
    assert guest.search_sessions({VERSION: 1, MODE: PARTY}) == (DONE, []), "another version of the game"
    assert guest.get_session(session)[1]["host"] == a and guest.get_session(session + 1)[0] == (FAILURE, NO_SUCH_SESSION)

    assert guest.add_participants(session, public=[b]) == DONE
    assert guest.add_participants(session, public=[b]) == (FAILURE, ALREADY_IN)
    result, players = host.participants(session)
    assert result == DONE and sorted(players) == sorted([a, b])
    assert host.update_session(session, {VERSION: 5}) == DONE
    assert guest.update_session(session, {VERSION: 6}) == (FAILURE, HOST_REQUIRED)
    assert guest.get_session(session)[1]["properties"][VERSION] == 5
    assert guest.remove_participants(session, [b]) == DONE
    assert guest.remove_participants(session, [b]) == (FAILURE, NOT_IN)
    assert host.abandon_session(session) == DONE
    assert guest.get_session(session)[0] == (FAILURE, NO_SUCH_SESSION)

    for c in (host, guest):  # what the client sent went to our server only
        assert {to for way, to, _ in c.packets if way == "out"} == {("127.0.0.1", server.port)}


def another_key(server):
    c = client(server, "Ajay", key="another")
    try:
        assert c.login(timeout=4)[0] != SUCCESS, "a client with another access key must not get in"
    except CallFailed:
        pass  # no answer at all, which is what the server does


def sealed(server):
    """The game's end is C++ with Monocypher, the server's is Rust with snow: that they understand each other is the test of both."""
    c = client(server, "Ajay")
    assert c.login() == DONE and c.connected()
    assert len(c.packets) > 8
    for way, _, data in c.packets:
        assert data[:4] == b"FC4S" and data[4] in ((1, 3) if way == "out" else (2, 3)), "not sealed"
    # nor by who undoes the library's own encryption, as anybody can
    for _, _, data in c.packets:
        for start in range(len(data)):
            plain = rc4(data[start:])
            assert b"Ajay" not in plain and b"correct" not in plain


def rc4(data, key=b"CD&ML"):
    s, j = list(range(256)), 0
    for i in range(256):
        j = (j + s[i] + key[i % 5]) % 256
        s[i], s[j] = s[j], s[i]
    out, i, j = bytearray(), 0, 0
    for b in data:
        i = (i + 1) % 256
        j = (j + s[i]) % 256
        s[i], s[j] = s[j], s[i]
        out.append(b ^ s[(s[i] + s[j]) % 256])
    return bytes(out)


def another_server(server):
    """Whoever answers at the address without the server's key gets the hello and nothing else."""
    c = client(server, "Ajay", server_key="09" + "00" * 31)
    try:
        assert c.login(timeout=4)[0] != SUCCESS
    except CallFailed:
        pass
    # what may come in is for the client before, whose port this one can get
    sent = [data[:5] for way, _, data in c.packets if way == "out"]
    assert sent and set(sent) == {b"FC4S\x01"}, sent


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.parse_args()
    with tempfile.TemporaryDirectory() as folder, Server(Path(folder)) as server:
        for test in (refused, private_match, another_key, sealed, another_server):
            test(server)
            print(f"ok    {test.__name__}", flush=True)
        assert server.process.poll() is None, "the server is gone"


if __name__ == "__main__":
    main()
