"""Every icon, cut from coloured glass. Each is a list of panes in a 128 x 128 square; the order here is the order in
the atlas, and icons.txt beside it says where each one landed."""

import math
import sys

from glass import mix, render

CELL, COLUMNS = 128, 12
INK = "#0b0d12"
L = lambda c, t=.38: mix(c, "#ffffff", t)
D = lambda c, t=.42: mix(c, "#0d0a2a", t)
ICONS = {}


def star(x, y, r, n=4, inner=.36, turn=0.0):
    pts = []
    for i in range(n * 2):
        a = math.tau * i / (n * 2) - math.pi / 2 + turn
        q = r if i % 2 == 0 else r * inner
        pts.append(f"{x + q * math.cos(a):.1f} {y + q * math.sin(a):.1f}")
    return "M" + "L".join(pts) + "Z"


def disc(x, y, r, ry=None):
    ry = ry or r
    return f"M{x - r} {y}A{r} {ry} 0 1 1 {x + r} {y}A{r} {ry} 0 1 1 {x - r} {y}Z"


def wedge(x, y, r0, r1, a0, a1):
    a0, a1 = math.radians(a0), math.radians(a1)
    p = lambda r, a: f"{x + r * math.cos(a):.1f} {y + r * math.sin(a):.1f}"
    return f"M{p(r0, a0)}L{p(r1, a0)}A{r1} {r1} 0 0 1 {p(r1, a1)}L{p(r0, a1)}" + (f"A{r0} {r0} 0 0 0 {p(r0, a0)}" if r0 else "") + "Z"


def mirror(panes):
    """The panes, and the same again the other way round (darker, away from the light)."""
    return panes + [(d, D(c, .24), w, "matrix(-1 0 0 1 128 0)" + (" " + t if t else "")) for d, c, w, t in map(full, panes)]


def full(p):
    d, c, *rest = p
    return (d, c, rest[0] if rest else 4, rest[1] if len(rest) > 1 else "")


def turned(panes, angle, x=64, y=64, scale=1.0):
    return [(d, c, w, f"rotate({angle} {x} {y}) translate({x} {y}) scale({scale}) translate({-x} {-y}) {t}") for d, c, w, t in map(full, panes)]


def icon(name, *panes, glow=None):
    ICONS[name] = (list(panes), glow)


# --- Materials ---
WOOD, STONE, STEEL, GOLD, BONE = "#a8642f", "#9aa4ae", "#b9c8da", "#ffbe3d", "#efe4c4"
RED, GREEN, BLUE, LEAF = "#e23b4a", "#35b56a", "#3a7bea", "#7ecb4f"

HAFT = [("M58 30L70 30L70 74L58 74Z", L(WOOD, .2)), ("M58 74L70 74L71 118L57 118Z", D(WOOD, .2))]
AXE = HAFT + [("M52 20L76 18L78 46L52 48Z", D(STONE, .25)), ("M52 20L52 48L36 60Q16 44 18 22L36 12Z", STONE), ("M36 12L36 60Q12 44 16 20Z", L(STONE, .5))]
PICK = HAFT + [("M50 22L78 22L78 40L50 40Z", D(STONE, .3)), ("M50 22L50 40Q28 42 8 58Q20 26 50 22Z", L(STONE, .35)), ("M78 22L78 40Q100 42 120 58Q108 26 78 22Z", STONE)]


def sword(blade, guard, grip, gem, wide=1.0):
    w = 9 * wide
    return [(f"M{64 - w} 82L{64 - w} 24L64 6L64 82Z", L(blade, .5)), (f"M{64 + w} 82L{64 + w} 24L64 6L64 82Z", blade),
            ("M58 92L70 92L70 112L58 112Z", grip), (f"M{38 - 4 * wide} 80L{90 + 4 * wide} 80L{86 + 4 * wide} 93L{42 - 4 * wide} 93Z", guard), (disc(64, 115, 8), gem)]


icon("stone_axe", *turned(AXE, 38, scale=1.02))
icon("logs", ("M10 84L74 84L74 110L10 110Q4 97 10 84Z", D(WOOD, .1)), (disc(76, 97, 13), BONE), (disc(76, 97, 6), L(WOOD)),
     ("M40 58L104 58L104 84L40 84Q34 71 40 58Z", WOOD), (disc(106, 71, 13), L(BONE)), (disc(106, 71, 6), L(WOOD)),
     ("M22 32L82 32L82 58L22 58Q16 45 22 32Z", L(WOOD, .22)), (disc(84, 45, 13), BONE), (disc(84, 45, 6), L(WOOD)))
icon("raw_pork", ("M24 78Q14 42 48 28Q66 20 84 30L64 62Z", "#ff9d9d"), ("M84 30Q112 42 108 70Q104 92 78 98L64 62Z", "#f06f7d"), ("M24 78Q34 104 78 98L64 62Z", "#d94d64"),
     (disc(62, 60, 13, 10), BONE), (disc(62, 60, 5), "#ffcbc2"))
icon("stone_pickaxe", *turned(PICK, 38, scale=1.02))
icon("stone", ("M14 84L34 44L62 56L56 104L26 106Z", STONE), ("M34 44L66 22L92 40L62 56Z", L(STONE, .55)), ("M92 40L116 78L98 104L56 104L62 56Z", D(STONE, .3)))
icon("stone_bar", ("M14 76L36 42L92 42L74 76Z", L(STONE, .55)), ("M92 42L114 76L102 98L74 76Z", D(STONE, .32)), ("M14 76L74 76L102 98L24 98Z", STONE))


def helm(c, trim, dark="#15182a"):
    return mirror([("M64 14Q28 16 24 58L24 96Q40 112 58 114L58 72L36 66L36 54L64 58Z", c)]) + [
        ("M58 58L70 58L70 114L58 114Z", dark), ("M36 54L58 58L58 72L36 66Z", dark, 3), ("M92 54L70 58L70 72L92 66Z", dark, 3), ("M59 12L69 12L70 58L58 58Z", trim)]


def plate(c, trim, mark):
    return mirror([("M44 22L64 36L64 76L32 70L30 34Z", c), ("M32 70L64 76L64 110Q44 108 36 98Z", D(c, .14)), ("M44 22L30 34L26 56Q8 54 10 36Q16 20 44 22Z", L(c, .35))]) + [(mark, trim, 3)]


def legs(c, d, trim, knee=None):
    p = mirror([("M34 26L64 26L64 44L58 70L32 66Z", c), ("M32 66L58 70L56 114L36 114Z", d)]) + [("M32 14L96 14L96 28L32 28Z", trim), ("M57 13L71 13L71 29L57 29Z", L(trim, .5), 3)]
    return p + (mirror([(knee, L(c, .5), 3)]) if knee else [])


def boots(c, d, trim):
    one = [("M62 30L92 30L90 76L60 76Z", c), ("M60 76L90 76Q114 84 116 104L58 104Z", L(c, .18)), ("M58 104L117 104L117 114L58 114Z", d), ("M59 20L95 20L94 34L60 34Z", trim)]
    back = [(p, D(q, .3), 4, "translate(-46 -8)") for p, q in one]
    return back + one


def glove(c, cuff, trim):
    return [("M40 62L34 30Q34 22 42 23L50 50Z", c), ("M50 50L50 20Q51 11 59 12L64 48Z", L(c, .3)), ("M64 48L68 15Q72 8 78 13L80 50Z", L(c, .18)), ("M80 50L86 26Q92 20 97 27L94 62Z", c),
            ("M40 62L50 48L94 50L94 84L46 84Z", c), ("M94 58L108 44Q118 44 114 56L94 84Z", D(c, .2)), ("M44 84L96 84L102 116L38 116Z", cuff), ("M42 82L98 82L99 93L41 93Z", trim, 3)]


def cape(c, d, trim, hem):
    return [("M44 26L64 32L64 114Q40 118 18 104Q32 62 44 26Z", c), ("M44 26L54 30L42 113Q28 112 18 104Q32 62 44 26Z", L(c, .25)), ("M84 26L64 32L64 114Q88 118 110 104Q96 62 84 26Z", d),
            ("M18 104Q40 118 64 114Q88 118 110 104L107 92Q86 105 64 101Q42 105 21 92Z", hem, 3), ("M40 16Q64 30 88 16L92 30Q64 46 36 30Z", trim), (disc(64, 31, 7), L(trim, .6), 3)]


def robe(c, d, trim, under):
    return [("M42 20L30 30L8 80L26 90L40 60Z", L(c, .15)), ("M86 20L98 30L120 80L102 90L88 60Z", D(c, .2)), ("M8 80L26 90L22 99L5 89Z", trim, 3), ("M120 80L102 90L106 99L123 89Z", trim, 3),
            ("M42 20L64 34L58 114L26 112L40 60Z", c), ("M86 20L64 34L70 114L102 112L88 60Z", d), ("M64 34L73 114L55 114Z", under), ("M38 62L90 62L91 74L37 74Z", trim), (star(64, 68, 9), L(trim, .6), 3)]


def hood(c, d, trim):
    return [("M64 8Q26 18 22 66L26 106L46 112L42 66Q46 42 64 38Z", c), ("M64 8Q102 18 106 66L102 106L82 112L86 66Q82 42 64 38Z", d), ("M64 38Q44 44 42 68L46 98Q64 108 82 98L86 68Q84 44 64 38Z", "#12101f"),
            ("M26 92Q64 120 102 92L106 114Q64 128 22 114Z", trim)]


icon("stone_helmet", *helm("#a9b3bd", "#cfd8df"))
icon("stone_platebody", *plate("#a3adb7", "#dbe3ea", "M64 46L76 62L64 82L52 62Z"))
icon("stone_platelegs", *legs("#a3adb7", "#7f8a96", "#6d5137", "M34 60L58 62L54 80L36 78Z"))
icon("stone_sword", *turned(sword("#a9b6c0", "#8b6a45", "#6a4327", "#cfd8df", 1.15), 42))
icon("coins", (disc(48, 92, 32, 15), D(GOLD, .2)), (disc(48, 80, 32, 15), GOLD), (disc(48, 68, 32, 15), L(GOLD, .5)), (disc(86, 74, 27), GOLD), (disc(86, 74, 18), L(GOLD, .55), 3), (star(86, 74, 13), D(GOLD, .15), 3))
icon("bread", ("M10 74Q12 42 50 36L58 96L24 96Q10 92 10 74Z", "#e39a45"), ("M50 36Q62 34 76 36L80 96L58 96Z", "#f6bc67"), ("M76 36Q116 42 118 74Q118 92 104 96L80 96Z", "#c87530"),
     ("M36 46L46 42L54 66L46 70Z", "#ffe3ad", 3), ("M60 40L70 40L74 66L64 66Z", "#ffe3ad", 3), ("M84 44L94 50L92 70L82 66Z", "#ffe3ad", 3))
icon("cheese", ("M10 72L96 30L118 62L118 70L10 76Z", "#ffe27a"), ("M10 76L118 70L118 102L10 106Z", "#ffbb33"), (disc(40, 92, 9), "#dd8a1c", 3), (disc(74, 84, 7), "#dd8a1c", 3), (disc(98, 92, 9), "#dd8a1c", 3), (disc(84, 54, 8, 6), "#ffc64f", 3))
icon("carrot", *turned([("M44 44Q64 32 84 44L76 74L50 70Z", "#ffa04a"), ("M50 70L76 74L64 122Z", "#ef7424"), ("M60 40L42 12L56 14L62 2L68 40Z", LEAF), ("M64 40L76 6L82 18L94 16L72 40Z", GREEN)], 40))
icon("cabbage", (disc(64, 66, 50, 46), "#3f9b46"), ("M64 20Q28 26 22 66Q34 98 64 108Q46 66 64 20Z", "#7ecb4f"), ("M64 20Q100 26 106 66Q94 98 64 108Q82 66 64 20Z", "#59b24a"), ("M64 20Q44 66 64 108Q84 66 64 20Z", "#c8ef8e"))
icon("raw_potato", ("M16 72Q20 34 58 30L66 70L40 98Q18 94 16 72Z", "#d9a765"), ("M58 30Q104 24 112 62L66 70Z", "#edc485"), ("M112 62Q114 96 74 102L40 98L66 70Z", "#b07c43"), (disc(46, 62, 4), "#7a5027", 2), (disc(82, 50, 4), "#7a5027", 2), (disc(76, 84, 4), "#7a5027", 2))


def ore(metal):
    return [("M12 88L30 46L58 58L54 106L24 108Z", "#78839a"), ("M30 46L64 22L94 42L58 58Z", "#a5b0c6"), ("M94 42L118 80L98 106L54 106L58 58Z", "#566078"),
            ("M32 72L46 66L50 82L38 92Z", metal, 3), ("M58 36L76 34L74 46L60 48Z", L(metal), 3), ("M72 68L92 62L98 82L80 92Z", metal, 3)]


icon("copper_ore", *ore("#ff8a45"))
icon("tin_ore", *ore("#dff1ff"))
icon("fishing_rod", ("M14 114L22 120L96 22L91 18Z", L(WOOD, .15)), ("M14 114L22 120L40 97L31 91Z", D(WOOD, .35)), (disc(46, 86, 9), STEEL), ("M92 18L97 21L107 82L103 82Z", "#e8f4ff", 2),
     (disc(105, 88, 9), RED), ("M103 97L108 97L108 108Q104 120 94 112L97 108Q103 111 103 104Z", STEEL, 3))


def trout(a, b, belly, fin):
    return turned([("M12 64Q36 34 82 50L88 64Z", a), ("M12 64Q36 94 82 78L88 64Z", belly), ("M34 48L66 46L66 82L40 81Z", b), ("M82 50L118 32L108 64L118 96L82 78L88 64Z", fin), ("M44 44L60 26L74 47Z", fin), (disc(25, 61, 5), "#10131c", 2)], -18)


icon("raw_trout", *trout("#6fb7d8", "#4b93c9", "#d8ecf4", "#3a6fb5"))
icon("cooked_trout", *trout("#e9a04c", "#c76f2c", "#ffd596", "#a2501f"))
icon("wardweave_cloak", *cape("#4c86d8", "#2c56a8", "#dfe8f5", "#8fd6ff"), (star(44, 72, 11), "#e9f6ff", 3), (star(84, 78, 9), "#e9f6ff", 3))

# --- The classes, in CharacterClass order: head, chest, hands, legs, feet, back, weapon ---
N, N2, NT = "#5f49a8", "#3c2c78", "#58e39a"
icon("necromancer_head", *hood(N, N2, "#7d62d6"), (disc(54, 72, 4), NT, 2), (disc(74, 72, 4), NT, 2))
icon("necromancer_chest", *robe(N, N2, "#58c98a", "#241a4c"))
icon("necromancer_hands", *glove(N, N2, NT))
icon("necromancer_legs", *legs(N, N2, "#58c98a"))
icon("necromancer_feet", *boots(N, "#1d1538", "#58c98a"))
icon("necromancer_back", *cape(N, N2, "#58c98a", "#8c6ff0"))
SKULL = [("M36 52Q34 14 64 12L64 66L46 66Q46 58 36 52Z", L(BONE, .4)), ("M92 52Q94 14 64 12L64 66L82 66Q82 58 92 52Z", BONE), ("M46 66L82 66L79 84L49 84Z", D(BONE, .1)), (disc(51, 44, 8), "#1b2a26", 3), (disc(77, 44, 8), "#1b2a26", 3), ("M64 52L69 62L59 62Z", "#1b2a26", 2)]
SKULL_LIT = SKULL[:3] + [(disc(51, 44, 8), NT, 3), (disc(77, 44, 8), NT, 3), SKULL[5]]
icon("necromancer_weapon", *turned([("M58 62L70 62L69 122L59 122Z", BONE), ("M57 84L71 84L71 92L57 92Z", "#7d62d6", 3)] + [(d, c, w, "translate(20 2) scale(.68)") for d, c, w, t in map(full, SKULL_LIT)], 38))

P, P2, PG = "#eef2fb", "#b9c6de", "#ffbe3d"
icon("paladin_head", *mirror([("M26 50Q8 40 6 10Q28 20 34 42Z", "#ffffff"), ("M26 62Q6 58 2 34Q22 40 30 52Z", "#dbe6fb")]), *helm(P, PG))
icon("paladin_chest", *plate(P, PG, star(64, 64, 22, 8, .5)))
icon("paladin_hands", *glove(P, P2, PG))
icon("paladin_legs", *legs(P, P2, PG, "M34 60L58 62L54 80L36 78Z"))
icon("paladin_feet", *boots(P, "#8a97b4", PG))
icon("paladin_back", *cape("#fdf3da", "#e2cf9f", PG, "#ffc94d"))
HAMMER = [("M58 52L70 52L70 118L58 118Z", "#9a5a2e"), ("M56 108L72 108L72 121L56 121Z", PG), ("M26 16L64 16L64 54L26 54Z", L(P)), ("M64 16L102 16L102 54L64 54Z", P2), ("M14 12L28 12L28 58L14 58Z", PG), ("M100 12L114 12L114 58L100 58Z", D(PG, .15)), (star(64, 35, 15, 8, .5), PG, 3)]
icon("paladin_weapon", *turned(HAMMER, 38, scale=.98))

B, B2, BG = "#c42c4c", "#8d1c3c", "#ffbe3d"
icon("bard_head", ("M64 44Q62 12 112 4Q118 34 80 58Z", "#3fc98a"), ("M68 46Q84 24 112 4Q100 40 80 58Z", "#1f9a6b", 3), ("M10 78Q14 42 58 44L64 84L14 90Z", L(B, .15)), ("M58 44Q104 44 112 76L112 86L64 84Z", B2), ("M12 84Q62 74 116 82L116 98Q62 92 12 102Z", BG), (disc(84, 88, 8), "#3fc98a", 3))
icon("bard_chest", *robe(B, B2, BG, "#1f9a6b"))
icon("bard_hands", *glove("#2aa877", B, BG))
icon("bard_legs", *legs(B, B2, BG), ("M44 32L51 32L48 64L42 64Z", BG, 2), ("M84 32L77 32L80 64L86 64Z", BG, 2))
icon("bard_feet", *boots("#b5703a", "#5d3319", BG))
icon("bard_back", *cape("#2fb37f", "#17785a", BG, B))
LUTE = [("M58 10L70 10L69 60L59 60Z", "#8a4d24"), ("M52 2L76 2L73 14L55 14Z", B), ("M64 50Q26 58 28 92Q32 120 64 122Z", "#ffb65c"), ("M64 50Q102 58 100 92Q96 120 64 122Z", "#d9822f"), (disc(64, 84, 12), "#3a1c12", 3), ("M50 106L78 106L78 112L50 112Z", "#5d3319", 3), ("M62.5 14L65.5 14L65.5 106L62.5 106Z", "#fff4d6", 1)]
icon("bard_weapon", *turned(LUTE, 36))

W, W2, WG = "#96a3b8", "#616d86", "#e2423f"
icon("warrior_head", ("M30 42Q30 4 74 4Q118 8 112 62L98 68Q100 30 64 28Q44 28 38 44Z", WG), ("M70 5Q118 8 112 62L98 68Q102 34 72 28Z", D(WG, .3)), *turned(helm(W, "#d98a45"), 0, 64, 90, .82))
icon("warrior_chest", *plate(W, WG, "M64 42L82 52L78 78L64 92L50 78L46 52Z"))
icon("warrior_hands", *glove(W, W2, WG))
icon("warrior_legs", *legs(W, W2, "#a8642f", "M34 60L58 62L54 80L36 78Z"))
icon("warrior_feet", *boots(W, "#3b4358", WG))
icon("warrior_back", *cape(WG, "#9c2034", "#d98a45", "#7c1630"))
icon("warrior_weapon", *turned(sword("#a9bdd6", "#d98a45", "#8d1c2c", WG, 1.55), 42, scale=1.04))

R, R2, RG = "#3fa658", "#23713e", "#d6e36a"
icon("ranger_head", *hood(R, R2, "#9a6234"), (star(64, 111, 9), RG, 3))
icon("ranger_chest", *mirror([("M44 20L64 34L64 74L34 74L34 36Z", "#b5763d"), ("M34 74L64 74L64 112L32 108Z", "#8a5428"), ("M44 20L30 28L10 66L28 74L36 52Z", R)]), ("M38 30L50 24L92 96L86 108Z", "#5d3319"), ("M30 72L98 72L98 84L30 84Z", "#5d3319"), ("M57 70L71 70L71 86L57 86Z", RG, 3))
icon("ranger_hands", *glove("#b5763d", R, RG))
icon("ranger_legs", *legs("#a86b38", "#7c4a24", R2), ("M36 84L56 86L56 94L36 92Z", R, 3), ("M92 84L72 86L72 94L92 92Z", R, 3))
icon("ranger_feet", *boots("#a86b38", "#4a2a14", R))
icon("ranger_back", *cape(R, R2, "#9a6234", RG))
ARROW = [("M61 20L67 20L67 104L61 104Z", "#e0b274", 3), ("M64 2L77 26L64 21L51 26Z", STEEL), ("M61 92L50 104L50 122L61 111Z", RG, 3), ("M67 92L78 104L78 122L67 111Z", D(RG, .25), 3)]
icon("ranger_weapon", *turned([("M90 8L93 8L93 120L90 120Z", "#eef4ff", 1), ("M92 6Q34 24 30 64L44 64Q48 34 94 14Z", "#d9964a"), ("M92 122Q34 104 30 64L44 64Q48 94 94 114Z", "#a8642f"), ("M28 52L46 52L46 76L28 76Z", R)], 40), *turned(ARROW, 40, scale=.86))

Z, Z2, ZG = "#3566e8", "#213fae", "#ffd257"
icon("wizard_head", ("M70 6Q46 26 34 82L64 88Z", L(Z, .22)), ("M70 6Q98 14 102 32L82 30Q88 56 94 82L64 88Z", Z2), ("M4 92Q64 66 124 92Q110 114 64 114Q18 114 4 92Z", Z), ("M33 76Q64 90 95 76L97 90Q64 104 31 90Z", ZG), (star(58, 54, 12, 5, .42), ZG, 3))
icon("wizard_chest", *robe(Z, Z2, ZG, "#c8dcff"), (star(44, 96, 8, 5, .42), ZG, 2), (star(86, 92, 7, 5, .42), ZG, 2))
icon("wizard_hands", *glove(Z, Z2, ZG))
icon("wizard_legs", *legs(Z, Z2, ZG))
icon("wizard_feet", *boots(Z, "#16245f", ZG))
icon("wizard_back", *cape(Z, Z2, ZG, "#8fb4ff"), (star(44, 76, 11, 5, .42), ZG, 3), (star(82, 64, 9, 5, .42), ZG, 3))
icon("wizard_weapon", *turned([("M58 50L70 50L68 122L60 122Z", "#8a5428"), ("M58 62L70 62L70 70L58 70Z", ZG, 3), ("M44 20Q38 46 58 56L64 46Q52 40 56 22Z", "#a8642f"), ("M84 20Q90 46 70 56L64 46Q76 40 72 22Z", "#7c4a24"), ("M64 2L78 20L64 44Z", "#ff7a2f"), ("M64 2L50 20L64 44Z", "#ffc34d")], 38), glow="#ff8a3a")

C, C2, CG = "#fbf5e4", "#d9d2bd", "#22b9ab"
icon("cleric_head", (wedge(64, 64, 40, 56, 180, 270), "#ffe08a", 3), (wedge(64, 64, 40, 56, 270, 360), PG, 3), ("M30 60Q64 22 98 60L98 78Q64 50 30 78Z", C), ("M30 78L20 116L42 112L44 66Z", "#eaf7f4"), ("M98 78L108 116L86 112L84 66Z", "#bfded9"), ("M28 62Q64 34 100 62L100 76Q64 50 28 76Z", PG), ("M64 36L76 52L64 70L52 52Z", CG))
icon("cleric_chest", *robe(C, C2, PG, CG))
icon("cleric_hands", *glove(C, CG, PG))
icon("cleric_legs", *legs(C, C2, CG))
icon("cleric_feet", *boots(C, "#8f8874", CG))
icon("cleric_back", ("M34 24Q64 46 94 24L102 44L82 54L84 114L66 108L66 58L62 58L62 108L44 114L46 54L26 44Z", CG), ("M46 54L62 58L62 108L44 114Z", L(CG, .25)), ("M44 96L62 92L62 108L44 114Z", PG, 3), ("M84 96L66 92L66 108L84 114Z", PG, 3), ("M50 70L54 70L54 78L58 78L58 82L54 82L54 89L50 89L50 82L47 82L47 78L50 78Z", "#fff7dc", 1), ("M74 70L78 70L78 78L82 78L82 82L78 82L78 89L74 89L74 82L70 82L70 78L74 78Z", "#fff7dc", 1))
icon("cleric_weapon", *turned([("M59 56L69 56L68 122L60 122Z", "#e9dcc0"), ("M58 72L70 72L70 80L58 80Z", CG, 3), ("M42 22L64 4L86 22L80 28L48 28Z", PG), ("M48 28L64 28L64 54L50 54Z", "#fff3b0"), ("M80 28L64 28L64 54L78 54Z", "#ffd257"), ("M46 52L82 52L78 62L50 62Z", D(PG, .1))], 38), glow="#ffe27a")

# --- Skills on the action bar: the whole square is glass ---


def scene(top, bottom, *panes, rays=10, centre=(64, 64)):
    """A square pane with rays of glass behind whatever is happening."""
    x, y = centre
    back = [(wedge(x, y, 0, 130, 360 / rays * i, 360 / rays * (i + 1)), mix(top, bottom, .5 + .5 * math.sin(math.radians(360 / rays * (i + .5)))) if i % 2 else mix(mix(top, bottom, .5 + .5 * math.sin(math.radians(360 / rays * (i + .5)))), "#ffffff", .14), 3) for i in range(rays)]
    return back + list(panes)


icon("shadow_blast", *scene("#3a2a86", "#1a1244", ("M6 118Q30 70 62 66L74 84Q50 88 6 118Z", "#7a4fe0"), ("M20 62Q44 50 66 58L62 68Q40 62 20 62Z", "#5b38c0"), ("M60 122Q64 98 80 84L90 92Q76 100 60 122Z", "#5b38c0"), (disc(82, 50, 32), "#8c5cf5"), (disc(82, 50, 21), "#2b1560"), (star(82, 50, 17), "#f3d9ff", 3)), glow="#a36bff")
icon("raise_dead", *scene("#1e8f66", "#0d3a3a", *[(d, c, w, "translate(0 -2)") for d, c, w, t in map(full, SKULL_LIT)], ("M0 100L30 90L64 100L98 90L128 100L128 128L0 128Z", "#3c2c46"), ("M30 96L24 82L31 80L36 92L38 78L45 78L44 94L54 84L58 90L46 106L32 106Z", BONE, 3)), glow="#58e39a")
icon("hammer_of_dawn", *scene("#ffb23e", "#d4562f", *turned(HAMMER, 200, scale=.82), ("M20 126L44 112L64 120L88 110L110 126Z", "#fff0b4", 3), rays=12), glow="#ffd257")
SHIELD = [("M64 12L64 118Q24 98 22 30Q46 28 64 12Z", "#fff1c4"), ("M64 12L64 118Q104 98 106 30Q82 28 64 12Z", "#ffcf5c")]
icon("dawns_aegis", *scene("#4f9be8", "#1f4f9e", *SHIELD, (star(64, 60, 30, 8, .52), "#ff9a3d"), (disc(64, 60, 11), "#fff6d6", 3)), glow="#ffe08a")
NOTE = [("M50 92L50 22L98 12L98 30L60 38L60 92Z", "#ffe3f0"), (disc(44, 94, 17, 13), "#ffffff"), ("M88 32L98 30L98 80L88 80Z", "#ffc2dc"), (disc(82, 82, 17, 13), "#ffd6e8")]
icon("piercing_note", *scene("#f0588f", "#8d1f66", *turned(NOTE, 8, scale=.92), rays=14), glow="#ff8fbe")
icon("song_of_courage", *scene("#ff9d3c", "#b8324a", *turned([(d, c, w, t) for d, c, w, t in map(full, LUTE)], 30, 64, 64, .8), ("M18 52L18 24L36 20L36 46L31 46L31 30L23 32L23 52Z", "#fff3c9", 3), ("M96 108L96 82L112 78L112 102L107 102L107 88L101 90L101 108Z", "#fff3c9", 3)))
icon("crushing_blow", *scene("#f0603a", "#7c1630", *turned(sword("#c9d8ec", "#ffbe3d", "#5d1a22", "#ffe08a", 1.5), 180, scale=.86), ("M10 126L30 104L48 116L64 102L82 116L100 104L118 126Z", "#ffd257", 3), rays=12))
icon("sweeping_steel", *scene("#6c86b8", "#25345e", (wedge(64, 64, 34, 54, 150, 235), "#f2f8ff", 3), (wedge(64, 64, 34, 54, 235, 320), "#b9d4f8", 3), (wedge(64, 64, 34, 54, 320, 400), "#7ea6e0", 3), (wedge(64, 64, 34, 54, 40, 80), "#4f78bd", 3), *turned(sword("#c9d8ec", "#ffbe3d", "#8d1c2c", RED, 1.25), 128, 64, 64, .74)))
icon("aimed_shot", *scene("#58b56a", "#1b5a45", (disc(64, 64, 46), "#f7f1de"), (disc(64, 64, 34), RED), (disc(64, 64, 22), "#f7f1de"), (disc(64, 64, 11), GOLD), *turned(ARROW, 225, 64, 64, .8)))
VINE = lambda y, c: (f"M14 {y + 6}Q40 {y - 16} 64 {y}Q90 {y + 16} 114 {y - 6}L114 {y + 6}Q88 {y + 28} 62 {y + 12}Q40 {y - 2} 14 {y + 18}Z", c, 3)
icon("snaring_arrow", *scene("#a7c24a", "#2c5f3a", *turned(ARROW, 180, 64, 60, .98), VINE(46, "#4fb457"), VINE(76, "#2f8f4b"), ("M30 40L40 24L44 42Z", RG, 3), ("M84 58L98 44L98 62Z", RG, 3), ("M34 72L48 60L46 76Z", RG, 3)))
FLAME = [("M64 6Q104 42 98 82Q92 118 64 120Q36 118 30 82Q28 62 44 44Q48 58 54 58Q50 30 64 6Z", "#ff5a2a"), ("M66 42Q92 70 84 96Q78 114 64 114Q46 112 44 92Q44 78 54 68Q58 78 62 76Q58 58 66 42Z", "#ffa02e"), ("M64 78Q78 92 72 104Q68 111 62 110Q52 106 54 94Q56 86 64 78Z", "#fff0a8", 3)]
icon("firebolt", *scene("#8a2a4e", "#3a1440", *turned(FLAME, 50, 64, 64, .96)), glow="#ff8a3a")
FLAKE = [p for i in range(6) for p in turned([("M60 64L60 22L64 12L68 22L68 64Z", "#ffffff" if i % 2 else "#d3efff", 3), ("M60 38L46 28L49 22L64 34L79 22L82 28L68 38L64 42Z", "#bfe6ff", 2)], i * 60)]
icon("ring_of_frost", *scene("#3a9be8", "#173f96", *[(wedge(64, 64, 46, 58, i * 30, i * 30 + 30), "#9fe0ff" if i % 2 else "#e2f7ff", 3) for i in range(12)], *turned(FLAKE, 0, 64, 64, .84)), glow="#9fe0ff")
icon("cleansing_light", *scene("#f6d873", "#3f9d9a", ("M48 0L80 0L104 128L24 128Z", "#fff6cf"), ("M58 0L70 0L78 128L50 128Z", "#ffffff"), (star(64, 62, 36, 4, .24), "#ffd257"), (star(64, 62, 20, 4, .4), "#ffffff", 3)), glow="#fff0a8")
icon("mending_light", *scene("#4fd08a", "#13675f", ("M64 112Q18 82 20 48Q26 22 48 26Q60 28 64 42Z", "#fff6dc"), ("M64 112Q110 82 108 48Q102 22 80 26Q68 28 64 42Z", "#ffe29a"), ("M56 48L72 48L72 60L84 60L84 76L72 76L72 88L56 88L56 76L44 76L44 60L56 60Z", "#2fbf7a")), glow="#a8ffd0")

# --- Trades ---
icon("lumbering", ("M22 90Q64 78 106 90L106 110Q64 124 22 110Z", WOOD), (disc(64, 90, 42, 12), BONE), (disc(64, 90, 22, 6), "#d9a765", 3), *turned(AXE, 48, 64, 64, .84))
icon("mining", *[(d, c, w, "translate(30 46) scale(.72)") for d, c, w, t in map(full, ore("#ff8a45"))], *turned(PICK, 30, 64, 64, .84))
icon("fishing", ("M0 92Q22 80 42 92Q64 104 86 92Q106 80 128 92L128 122L0 122Z", "#2f8fd0"), ("M0 106Q22 94 42 106Q64 118 86 106Q106 94 128 106L128 124L0 124Z", "#1d5fa8"), *[(d, c, w, t + " translate(20 6) scale(.72)") for d, c, w, t in map(full, trout("#8ed3ee", "#5aa8dc", "#e8f6fb", "#3a7bc8"))])
icon("cooking", *[(d, c, w, "translate(28 62) scale(.56)") for d, c, w, t in map(full, FLAME)], ("M18 42L64 42L64 92Q24 92 18 42Z", "#7d8ba3"), ("M110 42L64 42L64 92Q104 92 110 42Z", "#4f5b74"), ("M12 32L116 32L116 45L12 45Z", "#b9c8da"), ("M40 24Q34 12 44 4L50 8Q44 14 50 24Z", "#eaf2fb", 3), ("M74 24Q68 12 78 4L84 8Q78 14 84 24Z", "#eaf2fb", 3))

# --- The menu ---
icon("menu_character", ("M64 72Q14 76 14 118L64 118Z", RED), ("M64 72Q114 76 114 118L64 118Z", D(RED, .3)), ("M44 76L64 96L84 76L76 68L52 68Z", "#ffe0bd", 3), ("M64 12Q34 14 36 46Q40 72 64 76Z", "#ffdcb4"), ("M64 12Q94 14 92 46Q88 72 64 76Z", "#f0b98a"), ("M34 46Q28 8 64 6Q100 8 94 46Q84 28 64 30Q44 28 34 46Z", "#9a5527"))
icon("menu_skills", ("M64 22Q40 8 10 16L10 102Q40 96 64 112Z", "#fff1cf"), ("M64 22Q88 8 118 16L118 102Q88 96 64 112Z", "#ecd09a"), (star(64, 60, 34, 5, .42), "#ffb02e"), (star(64, 60, 15, 5, .42), "#fff3c0", 3))
icon("menu_quests", ("M28 14L100 14L100 112L28 112Z", "#fff1cf"), ("M28 14L64 14L64 112L28 112Z", "#ffe7b4"), ("M18 8L110 8Q120 15 110 24L18 24Q8 15 18 8Z", "#3a7bea"), ("M18 104L110 104Q120 112 110 120L18 120Q8 112 18 104Z", "#2456b0"), ("M58 36L70 36L68 72L60 72Z", RED), (disc(64, 86, 7), RED))
icon("menu_bag", ("M44 34Q40 10 64 10Q88 10 84 34L76 34Q78 18 64 18Q50 18 52 34Z", "#8a5428"), ("M24 44L64 44L64 116Q22 118 18 98Z", "#3fb873"), ("M104 44L64 44L64 116Q106 118 110 98Z", "#23865a"), ("M20 32L108 32L106 62Q64 88 22 62Z", "#5fd48e"), ("M54 58L74 58L74 82L54 82Z", GOLD), (disc(64, 68, 4), "#7a4a12", 2))
icon("menu_settings", *[(wedge(64, 64, 30, 56, a * 45 - 13, a * 45 + 13), "#b79bff" if a % 2 else "#d7c6ff") for a in range(8)], *[(wedge(64, 64, 18, 42, a * 60, a * 60 + 60), ["#8f6bf0", "#a585f7", "#7c56de"][a % 3]) for a in range(6)], (disc(64, 64, 17), "#171a24"), (star(64, 64, 11), "#ffe08a", 3))
icon("menu_logout", ("M26 118L26 56Q28 14 64 10Q100 14 102 56L102 118Z", "#8794ab"), ("M38 118L38 58Q42 26 64 24L64 118Z", "#d98a45"), ("M90 118L90 58Q86 26 64 24L64 118Z", "#a8592a"), ("M38 66L90 66L90 73L38 73Z", "#4f5b74", 2), ("M38 96L90 96L90 103L38 103Z", "#4f5b74", 2), (disc(74, 84, 6), GOLD, 3))
icon("menu_report", ("M64 10L120 110L64 110Z", "#e23b4a"), ("M64 10L8 110L64 110Z", "#ff6b6b"), ("M57 42L71 42L68 80L60 80Z", "#fff3e0", 3), (disc(64, 93, 7), "#fff3e0", 3))
icon("menu_staff", ("M64 10L64 118Q24 100 22 28Q46 26 64 10Z", "#4fa0f0"), ("M64 10L64 118Q104 100 106 28Q82 26 64 10Z", "#2456b0"), ("M64 36L78 56L64 88L50 56Z", "#ffe08a"))

# --- Stats, and the clock ---
icon("stat_strength", *turned(sword("#c9d8ec", "#ffbe3d", "#8d1c2c", RED, 1.4), 45), glow=None)
icon("stat_agility", ("M104 8Q48 18 30 74L48 84Z", "#8ee08f"), ("M104 8Q108 62 62 92L48 84Z", "#35a866"), ("M34 68L54 86L24 118L16 112Z", "#fff1cf"))
icon("stat_intellect", ("M64 30Q38 16 10 24L10 100Q40 94 64 110Z", "#8fc4ff"), ("M64 30Q90 16 118 24L118 100Q88 94 64 110Z", "#3a7bea"), (star(64, 50, 32), "#fff6d6"))
icon("stat_spirit", (FLAME[0][0], "#5fd6d6"), (FLAME[1][0], "#b6f5ea"), (FLAME[2][0], "#ffffff", 3))
icon("stat_stamina", ("M64 114Q14 80 16 44Q22 16 46 20Q60 24 64 40Z", "#ff6b74"), ("M64 114Q114 80 112 44Q106 16 82 20Q68 24 64 40Z", "#c8283e"), ("M30 44Q34 32 46 34L40 52Z", "#ffd6d2", 2))
icon("sun", *[(wedge(64, 64, 34, 58, a * 30 - 8, a * 30 + 8), "#ffb02e" if a % 2 else "#ff8a3a", 3) for a in range(12)], ("M64 32A32 32 0 0 0 64 96Z", "#fff0a8"), ("M64 32A32 32 0 0 1 64 96Z", "#ffcf4a"))
icon("moon", ("M78 10A54 54 0 1 0 112 92A46 46 0 0 1 78 10Z", "#cfe0ff"), ("M14 64A54 54 0 0 0 112 92A46 46 0 0 1 64 74Z", "#8fa9ea"), (star(96, 42, 17), "#fff6d6", 3))
icon("coin", (disc(64, 64, 50), GOLD), (disc(64, 64, 35), L(GOLD, .5), 3), (star(64, 64, 26), D(GOLD, .12), 3))
icon("experience", (star(64, 64, 58, 8, .6), "#ffb02e"), (star(64, 64, 34, 8, .6), "#fff0a8", 3))


def draw(name, at=(0, 0), cell=CELL):
    panes, glow = ICONS[name]
    out = [f'<g transform="translate({at[0]} {at[1]}) scale({cell / 128}) translate(5 5) scale(.92)">']
    full_square = panes[0][0].startswith("M64.0 64.0L") or name in ("",)
    if full_square:
        out.append(f'<clipPath id="c_{name}"><path d="M14 0L114 0L128 14L128 114L114 128L14 128L0 114L0 14Z"/></clipPath><g clip-path="url(#c_{name})">')
    group = []
    for p in panes:
        d, c, w, t = full(p)
        group.append(f'<g{f""" transform="{t}" """ if t else ""}><path d="{d}" fill="{c}" stroke="{INK}" stroke-width="{w + 1.2}" stroke-linejoin="round" vector-effect="none"/>'
                     f'<path d="{d}" fill="url(#sheen)"/><path d="{d}" fill="none" stroke="#fff" stroke-opacity=".28" stroke-width="1.1" transform="translate(.9 1.1)"/><path d="{d}" fill="none" stroke="{INK}" stroke-width="{w}" stroke-linejoin="round"/></g>')
    out.append("".join(group))
    if glow:
        out.append(f'<circle cx="64" cy="64" r="64" fill="{glow}" opacity=".2" filter="url(#soft)" style="mix-blend-mode:screen"/>' if full_square else "")
    if full_square:
        out.append('</g><path d="M14 0L114 0L128 14L128 114L114 128L14 128L0 114L0 14Z" fill="none" stroke="#0b0d12" stroke-width="6"/>')
    out.append("</g>")
    return "".join(out)


DEFS = '''<defs><linearGradient id="sheen" x1="0" y1="0" x2=".75" y2="1"><stop offset="0" stop-color="#fff" stop-opacity=".42"/><stop offset=".42" stop-color="#fff" stop-opacity=".03"/><stop offset="1" stop-color="#07031e" stop-opacity=".3"/></linearGradient>
<filter id="soft" x="-20%" y="-20%" width="140%" height="140%"><feGaussianBlur stdDeviation="16"/></filter></defs>'''


def sheet(names, columns, cell, background=""):
    rows = math.ceil(len(names) / columns)
    w, h = columns * cell, rows * cell
    return f'<svg width="{w}" height="{h}" xmlns="http://www.w3.org/2000/svg">{DEFS}{background}' + "".join(
        draw(n, (i % columns * cell, i // columns * cell), cell) for i, n in enumerate(names)) + "</svg>", w, h


if __name__ == "__main__":
    out = sys.argv[1]
    names = list(ICONS)
    body, w, h = sheet(names, COLUMNS, CELL)
    render(body, w, h, f"{out}/icons.png")
    with open(f"{out}/icons.txt", "w", encoding="ascii", newline="\n") as f:
        f.write(f"{COLUMNS} {math.ceil(len(names) / COLUMNS)}\n" + "\n".join(names) + "\n")
    if len(sys.argv) > 2:
        body, w, h = sheet(names, 14, 130, '<rect width="100%" height="100%" fill="#1b2029"/>')
        render(body, w, h, f"{out}/icons-check.png", False)
        small, w, h = sheet(names, 24, 50, '<rect width="100%" height="100%" fill="#1b2029"/>')
        render(small, w, h, f"{out}/icons-small.png", False)
    print(len(names), "icons")
