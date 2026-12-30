#!/usr/bin/env python3
"""Topologia SDN da Rede Ipe (RNP) no Mininet com controlador remoto ONOS."""

import sys
from mininet.cli import CLI
from mininet.log import info, setLogLevel
from mininet.net import Mininet
from mininet.node import Host, OVSKernelSwitch, RemoteController

SWITCHES = [f"s{i}" for i in range(2, 30)]

LINKS_SWITCHES = [
    ("s2", "s10"), ("s2", "s3"), ("s3", "s6"), ("s3", "s27"),
    ("s6", "s7"), ("s7", "s8"), ("s7", "s25"), ("s8", "s9"),
    ("s8", "s27"), ("s9", "s10"), ("s9", "s17"), ("s10", "s27"),
    ("s10", "s17"), ("s10", "s11"), ("s10", "s20"), ("s11", "s12"),
    ("s13", "s12"), ("s13", "s14"), ("s12", "s14"), ("s12", "s17"),
    ("s15", "s14"), ("s15", "s16"), ("s16", "s17"), ("s17", "s27"),
    ("s17", "s18"), ("s17", "s19"), ("s19", "s18"), ("s19", "s21"),
    ("s18", "s27"), ("s18", "s21"), ("s18", "s20"), ("s21", "s27"),
    ("s21", "s20"), ("s20", "s27"), ("s20", "s23"), ("s20", "s24"),
    ("s20", "s22"), ("s22", "s23"), ("s22", "s24"), ("s23", "s24"),
    ("s27", "s28"), ("s27", "s26"), ("s27", "s25"), ("s28", "s25"),
    ("s28", "s26"), ("s29", "s26"), ("s29", "s22"), ("s26", "s4"),
    ("s4", "s5"), ("s5", "s27"),
]


def criar_rede(ip_controlador="192.168.56.104"):
    net = Mininet(topo=None, build=False, ipBase="10.0.0.0/8")

    info(f"*** Adicionando controlador remoto ({ip_controlador})\n")
    c0 = net.addController(name="c0", controller=RemoteController, ip=ip_controlador)

    info("*** Adicionando 28 switches\n")
    sw = {nome: net.addSwitch(nome, cls=OVSKernelSwitch) for nome in SWITCHES}

    info("*** Adicionando hosts\n")
    h1 = net.addHost("h1", cls=Host, ip="10.0.0.1", defaultRoute=None)
    h2 = net.addHost("h2", cls=Host, ip="10.0.0.2", defaultRoute=None)

    info("*** Adicionando links\n")
    for a, b in LINKS_SWITCHES:
        net.addLink(sw[a], sw[b])
    net.addLink(h1, sw["s20"])
    net.addLink(h2, sw["s10"])

    net.build()
    for controller in net.controllers:
        controller.start()
    for nome in SWITCHES:
        net.get(nome).start([c0])

    CLI(net)
    net.stop()


if __name__ == "__main__":
    setLogLevel("info")
    ip = sys.argv[1] if len(sys.argv) > 1 else "192.168.56.104"
    criar_rede(ip)
