# Playing Miravelle

If you received a tester ZIP, extract the complete folder before opening `Miravelle.exe`. Keep the game and assets together. Use the launcher command supplied by the host if the server runs on another PC. For a local build, follow [Windows setup](SETUP.md).

## First steps on Velthymyr

1. Sign in or create an account. Choose a character or create one. If the character list fails to load, use **Retry** before creating anything.
2. Find Kyron on the road outside the castle gate. Right-click him and advance the conversation to start *Report for Duty*. An **!** marks an offer and a **?** marks a turn-in.
3. Go through the gate and speak to Lieutenant Kylia in the courtyard. If she sends you back, check the journal for *Report for Duty* and finish Kyron's conversation.
4. Take *A Strong Back* from Kylia. Meet Carla in the Abandoned Village, then take *Logs for Carla*. Check the bag after gathering.
5. Follow the journal to Chum and Father Joshua. Chat unlocks when you start *Speak Up*. Player reports unlock when you start *Keeping the Peace*.

*Choosing a Path* comes at the Heroes' Guild in the Whisperwood, south of Kingsreach. Speak to any of the seven trainers, whose names show their class when you hover over them. Choosing is permanent and takes a click on the button, so **Space** won't do it by accident. Your two skills then appear on the action bar, and your trainer has a quest to try them on.

Later, Tobin stands at the end of the jetty on the lake in the eastern woods. Fish from the open bank beside the jetty once you have learned the skill. For the full story order, see the [quest index](CONTENT.md#quests), which contains spoilers.

## Controls

| Input | In the world |
|---|---|
| Left-click open ground | Move there. Hold to steer towards the cursor. |
| Left-click an NPC | Select them. Look for the focus ring at their feet. |
| Right-click | Talk to an NPC, attack a creature or loot an eligible corpse |
| Right-drag / mouse wheel | Turn the camera / zoom. Click the compass north marker to face north. |
| Arrow keys | Rotate and tilt the camera |
| Left Shift / Space | Walk while held / jump |
| Tab / Shift+Tab | Cycle targets forward / backward |
| 1–8 | Use an action bar slot |
| M / Q | World map / quest journal |
| B / C / K | Bag / character and equipment / skills |
| Enter / slash | Open chat or start a command when available |
| F2 | Arrange the HUD in player view |
| F1 | Toggle the free camera. Press again to return to the player. |

During dialogue, **Space** or **Enter** advances the conversation. Scroll or use the up and down arrows to read long text. In the quest journal, scroll over the list or the selected quest to move them independently.

## Arrange the interface

Press **F2** in player view or choose **Settings > Edit HUD**. Drag the player, target, map and clock, quest tracker, chat, abilities, experience bar or menu. The outlines show where things will appear even if you have no target or active quest.

- Hold **Space** to hide the editor controls and drag behind them.
- Press **Tab** to select an overlapping element. Use the arrows to move one pixel or hold **Shift** for ten.
- Right-click one element to reset it. **Reset all** also clears custom window positions when you save.
- **Save**, **Enter** or **F2** applies the layout. **Cancel** or **Esc** discards the draft. The world keeps running while you edit.

Outside the editor, drag the title bar of the bag, character or skills window. These changes save immediately. Banking temporarily keeps the windows together. Layouts are stored with your local game settings and shared across characters on this Windows profile.

## If the connection drops

Controls pause during reconnection. The world normally keeps your character for 60 seconds. Once it detects the disconnect, combat pauses and your previous attack target clears. See [reconnect behaviour](ACTIVITIES.md#reconnecting-during-combat). On resume, check your position, health, bag, bank and quest progress before repeating an interrupted action. The server may have completed it before the reply was lost.

Use **Esc** or the return button to leave the reconnect screen. Sign in again if the login session has also ended. If an update is required, install the matching client and assets together. Report unexpected identity changes to the host before proceeding.

## Multiplayer smoke test

Use [account multiplayer](SETUP.md#account-multiplayer) and a test character. Record the build and character's starting quest before each run.

| Action | Expected result |
|---|---|
| Finish a conversation and reopen the journal | The new objective or completion appears once |
| Gather a resource, then log out and re-enter | Quantity and progress match the last confirmed state |
| Bring a second player nearby in the same story phase | Both see movement and equipment. Moving well out of range removes the other character. |
| Reconnect after an interruption during gathering | Server progress returns. Check quantities before restarting the action. |
| Talk to a teller after completing *A Word with the Tellers* | Deposit and withdraw a known quantity. The combined bag and bank total stays constant. |


## Reporting a client problem

Open **Settings → Diagnostics** and choose **Current session** or **Previous session**. After a crash, restart once and choose **Previous session**. The client writes a local text file and shows its location. Nothing is sent automatically.

If the game cannot start, open PowerShell in the folder containing `Miravelle.exe` and run

```powershell
.\Miravelle.exe --export-diagnostics     # Most recent session, including a failed launch
.\Miravelle.exe --export-diagnostics 2   # One session earlier
```

Numbers 1 through 5 select sessions from newest to oldest. Export works without graphics or a login and does not start another session. Each export replaces `%APPDATA%\Miravelle\Miravelle\diagnostics\report.txt`. Check the timestamp and review the contents before attaching **only report.txt** to a bug report.

The client keeps five summaries of up to 4 KiB each in the same folder. They contain the build, protocol, UTC time, exit status, available OpenGL driver and renderer details, and up to 24 recent diagnostic events. The events use predefined descriptions and exclude chat, account details, settings, tickets and raw error messages. An interrupted session has no recorded exit, which can also happen after a forced close or power loss. If the folder cannot be written, gameplay continues without recording the session.
