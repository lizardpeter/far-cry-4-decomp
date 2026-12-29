#!/usr/bin/env python3
"""Two games behind real address translation, on one Linux machine: does each kind of router let them through?

    sudo python3 tests/online/nat.py

Each home is a network namespace with a router of its own (nftables), the internet one that routes between them. What plays is
enhanced/online/paths.cpp, as in the game, and what helps is server/server/src/tunnel.rs, as in the server. Needs root, ip,
nft, g++ or clang++, and cargo. It changes nothing outside its namespaces.
"""
import shutil
import subprocess
import sys
import tempfile
import time
from pathlib import Path

from players import KEY, build

ROOT = Path(__file__).resolve().parents[2]
SERVER = "203.0.113.1"
SECONDS = 12


def sh(command, **more):
    return subprocess.run(command, shell=True, check=True, capture_output=True, text=True, **more).stdout


# How a router chooses the outer port, and whom it lets in: only answers to what went out, from exactly there.
KINDS = {
    "home": "masquerade",                # keeps the port where it can, as nearly every home router
    "strict": "masquerade fully-random",  # another port for every destination: "symmetric", as in many mobile networks
    "open": None,                        # no translation: a public address of its own
}


class World:
    def __init__(self):
        self.spaces = []

    def space(self, name):
        name = "fc4-" + name
        sh(f"ip netns add {name}; ip -n {name} link set lo up")
        self.spaces.append(name)
        return name

    def __enter__(self):
        subprocess.run("ip netns del fc4-net", shell=True, capture_output=True)
        net = self.net = self.space("net")
        sh(f"ip -n {net} addr add {SERVER}/32 dev lo; ip netns exec {net} sysctl -qw net.ipv4.ip_forward=1")
        return self

    def __exit__(self, *_):
        for s in reversed(self.spaces):
            subprocess.run(f"ip netns pids {s} | xargs -r kill -9; ip netns del {s}", shell=True, capture_output=True)

    def link(self, inner, device, address, outer, name, gateway):
        """A cable: `device` with `address` in one namespace, `name` with `gateway` in the other, which routes there."""
        sh(f"""set -e; ip -n {inner} link add {device} type veth peer name {name} netns {outer}
            ip -n {outer} addr add {gateway}/32 dev {name}; ip -n {outer} link set {name} up
            ip -n {inner} addr add {address}/32 dev {device}; ip -n {inner} link set {device} up
            ip -n {outer} route add {address}/32 dev {name}; ip -n {inner} route add {gateway}/32 dev {device}
            ip -n {inner} route add default via {gateway}""")

    def home(self, number, kind, players=1):
        """Namespaces of the players of a home whose router has the public address 203.0.113.<number>."""
        public = f"203.0.113.{number}"
        if KINDS[kind] is None:
            one = self.space(f"p{number}-1")
            self.link(one, "eth", public, self.net, f"p{number}", "203.0.113.254")
            return [one]
        router = self.space(f"r{number}")
        self.link(router, "wan", public, self.net, f"p{number}", "203.0.113.254")
        sh(f"ip netns exec {router} sysctl -qw net.ipv4.ip_forward=1")
        rules = f"""table ip r {{
            chain post {{ type nat hook postrouting priority 100; oifname "wan" {KINDS[kind]}; }}
            chain forward {{ type filter hook forward priority 0; policy drop;
                iifname "lan*" accept; ct state established,related accept; }}
            chain input {{ type filter hook input priority 0; policy drop; iifname "lan*" accept; ct state established accept; }}
        }}"""
        sh(f"ip netns exec {router} nft -f -", input=rules)
        all_ = []
        for i in range(players):
            p = self.space(f"p{number}-{i + 1}")
            self.link(p, "eth", f"192.168.1.{10 + i}", router, f"lan{i}", "192.168.1.1")
            all_.append(p)
        return all_


def play(tools, homes, during=None, seconds=SECONDS):
    """Every player with every other; the lines of nat_peer."""
    with World() as world:
        spaces = [p for i, (kind, players) in enumerate(homes) for p in world.home(10 + i, kind, players)]
        server = subprocess.Popen(["ip", "netns", "exec", world.net, tools / "server", f"{SERVER}:21000", KEY])
        time.sleep(0.3)
        numbers = list(range(1, len(spaces) + 1))
        games = [subprocess.Popen(["ip", "netns", "exec", s, tools / "peer", str(n), SERVER, KEY, str(seconds)]
                                  + [str(o) for o in numbers if o != n], stdout=subprocess.PIPE, text=True)
                 for n, s in zip(numbers, spaces)]
        if during:
            during(world, server)
        lines = [line for g in games for line in g.communicate()[0].splitlines()]
        server.kill()
        server.wait()
    return lines


def check(name, lines, way, least=0.97, longest_gap=500):
    problems = []
    for line in lines:
        w = line.split()
        sent, got, wrong, gap = int(w[2]), int(w[4]), int(w[6]), int(w[8])
        if way and w[0] != way:
            problems.append(f"went {w[0]}")
        if got < least * sent or wrong or gap > longest_gap:
            problems.append(f"{got} of {sent}, {wrong} wrong, longest silence {gap} ms")
    print(f"{'FAIL' if problems or not lines else 'ok  '}  {name}: {problems or lines[0]}")
    return bool(problems or not lines)


def server_dies(world, server):
    time.sleep(6)
    server.kill()


def server_starts_again(world, server):
    """It has forgotten everybody. The games notice at their next hello."""
    time.sleep(3)
    server.kill()
    again = subprocess.Popen(server.args)
    server.kill, server.wait = again.kill, again.wait


def way_closes(world, server):
    """Halfway, one router drops what comes directly; the server still gets through."""
    time.sleep(6)
    sh(f"ip netns exec fc4-r10 nft add chain ip r late '{{ type filter hook prerouting priority -300; }}'")
    sh(f"ip netns exec fc4-r10 nft add rule ip r late iifname wan ip saddr != {SERVER} drop")


def main():
    tools = Path(tempfile.mkdtemp())
    peer, server = build(tools, "nat_peer.cpp")
    shutil.copy(peer, tools / "peer")
    shutil.copy(server, tools / "server")
    failed = 0
    failed += check("two homes", play(tools, [("home", 1), ("home", 1)]), "direct")
    failed += check("a home and an open address", play(tools, [("home", 1), ("open", 1)]), "direct")
    failed += check("a strict router and an open address", play(tools, [("strict", 1), ("open", 1)]), "direct")
    failed += check("two strict routers", play(tools, [("strict", 1), ("strict", 1)]), "server")
    failed += check("a home and a strict router", play(tools, [("home", 1), ("strict", 1)]), None)
    failed += check("two players in one home", play(tools, [("home", 2)]), "direct")
    failed += check("five players in three homes", play(tools, [("home", 2), ("home", 2), ("open", 1)]), "direct")
    failed += check("the server stops during the game", play(tools, [("home", 1), ("home", 1)], server_dies), "direct")
    # up to 10 s until the next hello and 2 s until they are sure
    failed += check("the server starts again and has to pass everything on",
                    play(tools, [("strict", 1), ("strict", 1)], server_starts_again, 24), "server", 0.4, 13000)
    # everything sent in the seconds until the game notices is lost
    failed += check("the direct way closes", play(tools, [("home", 1), ("home", 1)], way_closes), "server", 0.55, 5500)
    shutil.rmtree(tools)
    print(f"{failed} failure(s)")
    return failed


if __name__ == "__main__":
    sys.exit(main())
