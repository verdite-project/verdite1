"""The knight: its part table (builder space, see body.py) and the rig that poses it."""
import math
import numpy as np
from body import Part, PLAYER, INK
from obj_helmet import add_obj

DARK = (24, 22, 20)
LEATHER = 'leather'
HEAD_PIVOT = (0, 1530, 0)
TORSO_PIVOT = (0, 1080, 0)

# The helmets, in kf::online_player_helmet_count's order: each builds its pieces on a part that
# follows the head. They are OBJ files in helmets/ (obj_helmet.py), made by BruceyBoi0 in Blender. A new
# helmet is a new entry at the end and its name in port/ext/coop_profile.cpp.
HELMET_FILES = ['round_helm', 'houndskull_helm', 'armet_helm', 'flat_helm', 'frogmouth_helm', 'heide_helm',
                'hooded_helm', 'sallet_helm', 'secutor_helm', 'skull_cap', 'winged_helm', 'wise_helm']

def from_file(name):
    def build(helm, colour):
        add_obj(helm, name, {'metal': 'knight', 'dark': DARK, 'player_colour': colour})
    build.__name__ = name
    return build

HELMETS = [from_file(name) for name in HELMET_FILES]

def helmets(colour=PLAYER):
    """Each helmet as a part of its own on the head's pivot."""
    out = []
    for i, build in enumerate(HELMETS):
        helm = Part(f'helmet_{i}', 'head', HEAD_PIVOT)
        build(helm, colour)
        out.append(helm)
    return out

# The marks a tabard's chest can carry, in kf::online_player_symbol_count's order, the same front
# and back: rectangles across it (left, top, right, bottom, 0 to 1). The first is none. A new symbol
# is a new entry at the end and its name in port/ext/coop_profile.cpp.
CROSS = ((0.39, 0.12, 0.61, 0.88), (0.14, 0.28, 0.39, 0.46), (0.61, 0.28, 0.86, 0.46))
SYMBOLS = [(), CROSS]

# How much nearer than it is the game sorts a tabard, in model units (online_player_draw_object's
# depth bias): the breastplate's large faces would otherwise draw over its small ones. Under what
# an arm in front of the chest leads it by.
TABARD_DEPTH_BIAS = 104

def tabards(colour=PLAYER, ink=INK):
    """The tabard's chest once per symbol, each a part of its own on the torso's pivot."""
    out = []
    for i, marks in enumerate(SYMBOLS):
        tabard = Part(f'tabard_{i}', 'torso', TORSO_PIVOT)
        tabard.panel([(-130, 1420, 152), (130, 1420, 152), (-134, 1090, 131), (134, 1090, 131)], 10, colour, marks=marks, ink=ink)
        tabard.panel([(130, 1425, -136), (-130, 1425, -136), (134, 1090, -126), (-134, 1090, -126)], 10, colour, marks=marks, ink=ink)
        out.append(tabard)
    return out

def badges(colour=PLAYER, ink=INK):
    """Each symbol but none on a sheet of the player's colour, for the title's PROFILE page: the
    picture behind it is too dark for a black mark alone. Each a part of its own."""
    out = []
    for i, marks in enumerate(SYMBOLS[1:], 1):
        badge = Part(f'badge_{i}', None, (0, 1000, 0))
        badge.sheet(260, 330, colour, marks, ink)
        out.append(badge)
    return out

def knight(helmet=0, colour=PLAYER, symbol=0, ink=INK):
    """The knight's parts; with a symbol (an index of SYMBOLS) and a helmet (an index of HELMETS)
    those follow them, as a picture shows it; with None the parts alone, as the game's model has
    them."""
    parts = []
    def part(name, parent, pivot):
        p = Part(name, parent, pivot); parts.append(p); return p
    M = 'knight'   # the NPC knights' grey metal

    # Pelvis: the root. Faulds, a leather belt, the tabard's skirt front and back.
    pelvis = part('pelvis', None, (0, 960, 0))
    pelvis.loft([((0, 850, 0), 175, 118), ((0, 960, 0), 192, 126), ((0, 1070, 0), 182, 122)], 8, M, caps=(True, False))
    pelvis.loft([((0, 1040, 0), 196, 132), ((0, 1100, 0), 192, 130)], 8, LEATHER)
    pelvis.panel([(-135, 1050, 138), (135, 1050, 138), (-165, 590, 158), (165, 590, 158)], 16, colour)
    pelvis.panel([(135, 1050, -134), (-135, 1050, -134), (165, 590, -154), (-165, 590, -154)], 16, colour)

    # Torso: breastplate, pauldrons; the tabard's chest is a part of its own (tabards()).
    torso = part('torso', 'pelvis', TORSO_PIVOT)
    torso.loft([((0, 1075, 0), 182, 122), ((0, 1220, 6), 212, 140), ((0, 1380, 8), 236, 146),
                ((0, 1480, 0), 214, 126), ((0, 1530, 0), 100, 78)], 8, M)
    for s in (1, -1):
        torso.loft([((s * 190, 1470, 0), 108, 138), ((s * 290, 1485, 0), 104, 134), ((s * 356, 1440, 0), 70, 96)],
                   6, M, axis='x', phase=0)

    # Head: the mail coif; the helmet is a part of its own (helmets()).
    head = part('head', 'torso', HEAD_PIVOT)
    head.loft([((0, 1500, 0), 80, 80), ((0, 1580, 0), 78, 80)], 6, M, caps=(False, False))

    # Arms: a sleeve in the player's colour from the shoulder, a flared gauntlet from the elbow.
    # The hands are parts of their own, after the legs: the right one gives way to a weapon's.
    for side, s in (('r', 1), ('l', -1)):
        upper = part('upper_arm_' + side, 'torso', (s * 272, 1455, 0))
        upper.loft([((s * 272, 1460, 0), 82, 84), ((s * 276, 1310, 0), 78, 80), ((s * 278, 1170, 0), 72, 74)], 6, colour)
        fore = part('forearm_' + side, 'upper_arm_' + side, (s * 278, 1160, 0))
        fore.loft([((s * 278, 1175, 0), 76, 78), ((s * 278, 1060, 6), 78, 80), ((s * 278, 940, 8), 64, 66),
                   ((s * 278, 900, 8), 86, 88)], 6, 'plate')

    # Legs: thigh, knee cop, greave, boot.
    for side, s in (('r', 1), ('l', -1)):
        thigh = part('thigh_' + side, 'pelvis', (s * 108, 940, 0))
        thigh.loft([((s * 108, 970, 0), 100, 106), ((s * 112, 740, 4), 92, 98), ((s * 114, 540, 6), 78, 84)], 6, M)
        shin = part('shin_' + side, 'thigh_' + side, (s * 114, 525, 0))
        shin.loft([((s * 114, 575, 12), 74, 80), ((s * 114, 515, 20), 82, 88), ((s * 114, 455, 12), 74, 80)], 6, colour)
        shin.loft([((s * 114, 470, 4), 76, 84), ((s * 114, 310, -4), 74, 86), ((s * 114, 140, 0), 60, 66)], 6, M)
        shin.loft([((s * 114, 84, -78), 64, 84), ((s * 114, 74, 44), 66, 72), ((s * 114, 48, 186), 52, 46)],
                  6, LEATHER, axis='z', phase=0)

    for side, s in (('r', 1), ('l', -1)):
        hand = part('hand_' + side, 'forearm_' + side, (s * 278, 900, 8))
        hand.loft([((s * 278, 900, 10), 54, 46), ((s * 278, 820, 14), 52, 40), ((s * 278, 755, 18), 40, 30)], 6, 'plate')
    if symbol is not None:
        parts.append(tabards(colour, ink)[symbol])
    if helmet is not None:
        parts.append(helmets(colour)[helmet])
    return parts

# ---- rig: part transforms about pivots, parents first ------------------------------------
def rot(ax, a):
    c, s = math.cos(a), math.sin(a)
    if ax == 'x': return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])
    if ax == 'y': return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])

def posed(parts, pose, lift=0.0):
    """World (builder space) vertices per part. pose: name -> 3x3 rotation about the pivot,
    in the parent's frame; lift raises the whole body (negative lowers it)."""
    world = {}
    for p in parts:
        R = pose.get(p.name, np.eye(3))
        if p.parent:
            PR, PT = world[p.parent]
            # The pivot moves with the parent: x' = PR (pivot + R (x - pivot)) + PT
            M = PR @ R; T = PR @ p.pivot + PT - M @ p.pivot
        else:
            M = R; T = p.pivot - R @ p.pivot + np.array([0, lift, 0])
        world[p.name] = (M, T)
    return world
