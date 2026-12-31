# Daily lives

The people of the world get up, work, eat, talk, go to the tavern and go home. This page explains how to change what they do. Nothing here needs programming.

```
assets/data/routines/<settlement>.json   places, and how people spend their day among them
assets/data/routes/<settlement>.json     the way on foot between those places (made by a tool, never by hand)
```

A day in Miravelle lasts 48 real minutes, so an hour of theirs is two of ours.

## Changing someone's day

1. Edit the settlement's file in `assets/data/routines`.
2. If you moved a place, added one, or sent someone somewhere new, [bake the routes again](#baking-the-routes).
3. Restart the world server and the clients. Both must have the same files: the world refuses anyone whose routines differ.

To see an hour of the day without waiting for it, use a [preview](DEVELOPMENT.md): `Miravelle.exe --offline --quest the_king_across_the_sea complete --time 18.5 --spawn 1060 -30`. The sky holds still at that hour while people carry on from it.

## The file

```json
{
  "id": "brightwater",
  "origin": [1060, -40],
  "places": {
    "well_north": { "at": [0, 2.35], "look": [0, 0], "doing": "tend", "take": "bucket" },
    "table1_a1": { "at": [6.33, 10.72], "look": [6.5, 9.9], "doing": "drink" }
  },
  "people": {
    "hugo": {
      "pace": 1.3,
      "day": [
        { "from": 7, "visit": ["hugo_home", "well_north", "hugo_door"], "stay": [40, 80] },
        { "from": 18.5, "visit": ["table1_a1"] },
        { "from": 22, "visit": ["hugo_home"] }
      ],
      "says": ["Lovely day for it."]
    }
  },
  "chats": [
    { "who": ["hugo", "mags"], "lines": ["Morning, Mags.", "Is it? Already?"] }
  ]
}
```

| Field | Meaning |
|---|---|
| `origin` | Where in the world the places are measured from |
| `places.<name>.at` | Where they stand or sit, in metres east (x) and north (z) of the origin |
| `places.<name>.look` | The spot they face |
| `places.<name>.doing` | What they do there (below) |
| `places.<name>.take` | What they carry away to the next place: `bucket`, `basket`, `sack` or `firewood` |
| `people.<npc>.pace` | How fast they walk, in metres a second (1.25 if left out) |
| `day[].from` | The hour this part of the day starts, 0 to 24. Each must be later than the one before. |
| `day[].visit` | The places they go round. With only one, they stay there. |
| `day[].stay` | The shortest and longest stay at each, in real seconds (40 to 90 if left out) |
| `day[].order` | `"any"` to go round as the mood takes them, rather than in turn |
| `says` | Things they come out with now and then when a player is near |
| `chats` | A few words between two people who happen to be standing or sitting together, a line each in turn |

What someone can be doing: `stand`, `look`, `chat`, `sit`, `kneel`, `sweep`, `drink`, `read`, `write`, `music`, `hoe`, `tend`, `hammer`, `chop`, `cook`, `warm`, `call`, `play`, `guard`, `train`, `cast` and `indoors`.

- `sit` and `drink` are for seats. Put the place in the middle of the seat.
- `indoors` is for buildings nobody can enter. They walk to the door and are gone until they next come out. Put the place just inside it.

Mistakes are reported with the file and field when the game loads, as with [quests](QUESTS.md).

## Rules to know about

- **The first place of the first part is home.** Every day starts and ends there.
- **Anyone a quest needs can't go `indoors`**, or a player might not find them. The check tells you.
- **Bank tellers can't have a routine.** They stay at the counter.
- **Someone with no routine stays where they are.** Kylia, Kyron, the kings and the queen do, since their stories need them in place.
- **Two people don't take the same place at once.** Whoever is later in the file goes to the next one free. Give each at least as many places as they need for that, and let a place that only one person can fill all evening, such as a tavern seat, belong to one person at a time.

## Baking the routes

The bake finds a way on foot from each place to every other that someone might go to next, round the walls, stalls and seats. From the repository root, after a release build:

```powershell
.\build\release\bin\MiravelleServer.exe --world assets\world\velthymyr.collision --bake-routes assets\data\routes
```

It takes under a minute and lists any place that is inside something or can't be reached. Move those and run it again. Bake after changing the world's buildings and props too, once the [world is exported](DEVELOPMENT.md#world-exports). The release world check and the tests both catch routes that are out of date.

## How it works

Nobody's position goes over the network. The world server sends its clock, and where everyone is follows from that alone: [Routines.cpp](../shared/src/game/Routines.cpp) plans each settlement's day from the date and people's names, so every computer draws up the same plan. No two days are quite alike.

The client stops someone who is being talked to, and they hurry a little afterwards to catch up with their day. The server only accepts a conversation from a player who is near where that person is, or has been in the last ten minutes. A single conversation can last eight. Moving round one another, glancing at passers-by, greetings and overheard remarks happen on each player's own screen.
