"""Slot numbers are absolute simulation seconds. Station IDs start at one."""
from math import cos, sin, pi, sqrt
from env.ns3_env import Station


def site(d, i=0, count=1):
    a = 2*pi*i/count
    return tuple(round(1500*d*v, 6) for v in (cos(a), sin(a), 0))


def scene(fig, n):
    a, b = int(.4*n), int(.7*n)
    if fig == "6":
        ds = [1,2,3,4,5,1,4,2,3]
        p = [site(d, i, 9) for i, d in enumerate(ds)]
        nodes = [Station("dr", xyz) for xyz in p[:5]]
        nodes.extend([Station("aloha", p[5], q=.4), Station("aloha", p[6], q=.2),
                      Station("tdma", p[7], x_slots=3), Station("tdma", p[8], x_slots=3, offset=4)])
        return nodes, ds[:5], {}
    if fig == "7":
        return [Station("dr", site(i+1,i,4)) for i in range(4)], [1,2,3,4], {}
    if fig == "9a":
        # TDMA 2 is on the perpendicular bisector of the two AP positions.
        nodes = [Station("dr", site(5)), Station("tdma", (-3000,0,0), x_slots=3),
                 Station("tdma", (-750,1500*sqrt(8.75),0), x_slots=4, offset=4)]
        return nodes, [5], {a:("position",1,9000,0,0), b:("position",0,-1500,0,0)}
    if fig == "9b":
        nodes = [Station("dr", site(3)), Station("tdma", (-4500,0,0), slot_mask=0x300),
                 Station("aloha", (0,6000,0), q=.2)]
        return nodes, [3], {n//2:("mask",2,0x3f8)}
    if fig == "9c":
        nodes = [Station("dr", site(4)), Station("aloha", (-4500,0,0), q=.1),
                 Station("aloha", (0,3000,0), q=.6),
                 Station("tdma", (0,-9000,0), active=False, x_slots=2, offset=8)]
        return nodes, [4], {a:("active",3,False), b:("active",4,True)}
    raise ValueError(fig)
