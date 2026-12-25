# GS1 Events

Anything that is marked as executing on an NPC will also execute on clientside weapons, which are technically NPCs on the client.

This does NOT include serverside weapon scripts, which only respond to "serverside" action events that explicitly target the weapon.

Events with an empty "introduced" field have no known release date since they were serverside-only events that were never documented in release notes.

---
## compusdied

> introduced: beta 2<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ???<br>
> executed on: 🤖 npc<br>

Triggers when all of the baddies in the level have died.

---
## created

> introduced: 1.27<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 🌐 npc, control-npc<br>

Triggered when NPC is created or its script has been changed.  It will only be fired once for an NPC.

---
## emoticon

> introduced: after 2.10, before 2.17rev1, maybe 2.13rev3?<br>
> scope: 🧑 client<br>
> gserver support: ❌ (clientside)<br>
> official support: ❌<br>
> executed on: 🤖 npc<br>

Triggered when the player displays an emoticon.

---
## exploded

> introduced: beta 5<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggered when an NPC is touched by an explosion.

---
## firedonhorse

> introduced: 1.34r1<br>
> scope: 🧑 client<br>
> gserver support: ❌ (clientside)<br>
> official support: ❌<br>
> executed on: ⚔️ weapon npc<br>

Triggered on a weapon NPC when the player fires the weapon while on a horse.

---
## initialized

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 🌐 npc, control-npc<br>

Triggers when a serverside NPC is loaded from the disk on server start.

---
## itemdrop

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🌐 control-npc<br>

Triggers when an item is dropped on the ground, assuming the `itemdropevents` option is enabled in `serveroptions.txt`.

---
## keypressed

> introduced: 2.14<br>
> scope: 🧑 client<br>
> gserver support: ❌ (clientside)<br>
> official support: ❌<br>
> executed on: 🤖 npc<br>

Triggered on an NPC when a key is pressed.

Related message codes:
- `#p(0)` - keycode
- `#p(1)` - character

---
## mousedown

> introduced: 2.14<br>
> scope: 🧑 client<br>
> gserver support: ❌ (clientside)<br>
> official support: ❌<br>
> executed on: 🤖 npc<br>

Triggered on an NPC when the player presses the mouse button down.

Related flags:
- [leftmousebutton](scripting-gs1-flags.md#leftmousebutton)
- [middlemousebutton](scripting-gs1-flags.md#middlemousebutton)
- [rightmousebutton](scripting-gs1-flags.md#rightmousebutton)

Related [variables](scripting-gs1-variables.md#game-client):
- `mousex`
- `mousey`
- `mousebuttons`
- `mousescreenx`
- `mousescreeny`

---
## mouseup

> introduced: 2.14<br>
> scope: 🧑 client<br>
> gserver support: ❌ (clientside)<br>
> official support: ❌<br>
> executed on: 🤖 npc<br>

Triggered on an NPC when the player releases the mouse button.

Related flags:
- [leftmousebutton](scripting-gs1-flags.md#leftmousebutton)
- [middlemousebutton](scripting-gs1-flags.md#middlemousebutton)
- [rightmousebutton](scripting-gs1-flags.md#rightmousebutton)

Related [variables](scripting-gs1-variables.md#game-client):
- `mousex`
- `mousey`
- `mousebuttons`
- `mousescreenx`
- `mousescreeny`

---
## mousewheel

> introduced: 2.14<br>
> scope: 🧑 client<br>
> gserver support: ❌ (clientside)<br>
> official support: ❌<br>
> executed on: 🤖 npc<br>

Triggered on an NPC when the player scrolls the mouse wheel.

Related flags: [mousewheeldelta](scripting-gs1-flags.md#mousewheeldelta).

---
## movementfinished

> introduced: 2.03<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggers after all movement commands have finished executing, assuming the 'inform when done' option was set.

See: [move](scripting-gs1-commands.md#move).

---
## npcwarped

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggers when an NPC changes level.

---
## playerchats

> introduced: 1.21<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggers when a player's chat text changes.

---
## playerdies

> introduced: 2.01<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ???<br>
> executed on: 🤖 npc<br>

Triggers when a player dies.

---
## playerendsreading

> introduced: beta 3<br>
> scope: 🧑 client<br>
> gserver support: ❌ (clientside)<br>
> official support: ❌<br>
> executed on: 🤖 npc<br>

Triggers when a player finishes reading a sign.

---
## playerenters

> introduced: beta 2<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggers when a player enters the level.

---
## playerhurt

#### alt: playerhurted (GR serverside supported)

> introduced: 2.01<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ???<br>
> executed on: 🤖 npc<br>

Triggers when a player loses health.

---
## playerkilled

> introduced: between 5.12 and 6.036 (GS2)<br>
> scope: 🧑💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ❌ (GS2 only)<br>
> executed on: 🌐 control-npc<br>

Triggers when a player kills another player.

This event only existed for GS2, but **gs2emu** supports it for GS1 too.

Related message codes:
- `#p(0)` - victim's account name
- `#p(1)` - killer's account name

```
if (playerkilled) {
  with (getplayer(#p(0))) {
    setplayerprop #c,I hath been defeated.;
  }
}
```

---
## playerlaysitem

> introduced: beta 2<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ???<br>
> executed on: 🤖 npc<br>

Triggers when a player drops an item on the ground.

---
## playerleaves

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggers when a player leaves the level.

---
## playerlogin

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🌐 control-npc<br>

Triggers when a player logs into the server.

---
## playerlogout

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🌐 control-npc<br>

Triggers when a player logs out of the server.

---
## playertouchsme

#### alt: playertouchesme

> introduced: beta 2<br>
> scope: 🧑 💻 client and server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggers on an NPC when a player touches it.

---
## playertouchsother

#### alt: playertouchesother

> introduced: beta 2<br>
> scope: 🧑 💻 client and server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggers on an NPC when a player touches some other NPC.

---
## pm

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🌐 control-npc<br>

Triggers when a player sends a private message to the NPC-Server player.

---
## receivetext

> introduced: 4.0<br>
> scope: 🧑 💻 client and server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Triggers when an NPC (or client weapon) receives information requested via [requesttext](scripting-gs1-commands.md#requesttext) or [sendtext](scripting-gs1-commands.md#sendtext).

The received text lines are stored in the [#p(index)](scripting-gs1-messagecodes.md#p) message codes and the amount of lines is stored in [paramscount](scripting-gs1-variables.md#triggeraction).

---
## rcchat

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🌐 control-npc<br>

Triggers whenever an RC player sends an RC chat message starting with `/npc`.

The chat message is ran through [tokenize](scripting-gs1-commands.md#tokenize) and [#p(index)](scripting-gs1-messagecodes.md#p) parameters are created.

---
## serverlisterconnect

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🌐 control-npc<br>

Triggers when the server makes a connection to the server list.

---
## timeout

> introduced: beta 5<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 🌐 npc, control-npc<br>

Triggers when a timeout occurs on the NPC.

---
## triggeraction events

`action...`

> introduced: 2.03<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 🌐 npc, control-npc<br>

| Event | Introduced | Description |
| ----- | ---------- | ----------- |
| actionplayeronline |      | Triggers on Control-NPCs when a player logs in. |
| actionclientside   | 2.21 | Triggers on clientside weapon scripts. |
| actionserverside   |      | Triggers on a serverside weapon when a client sends the `serverside` [triggeraction](scripting-gs1-commands.md#triggeraction). |
| actionserverside   | 5.00rev6 | Triggers on a serverside NPC when a client sends the `servernpc` [triggeraction](scripting-gs1-commands.md#triggeraction). |
| actionserver...    |      | Triggers on Control-NPCs. |
| actionpushed       |      | Triggers when an NPC is pushed, [#p(0)](scripting-gs1-messagecodes.md#p) is the direction of the push. |
| actionpulled       |      | Triggers when an NPC is pulled, [#p(0)](scripting-gs1-messagecodes.md#p) is the direction of the pull. |
| actionprojectile   | 2.14 | Triggers on clients when a projectile collides with an npc or player<br>- triggers on Control-NPCs when a player spawned projectile collides or lands. |
| actionsprojectile  | 2.14 | Triggers on Control-NPCs when a serverside spawned projectile collides or lands. |
| actionprojectile2  | 2.19 | Triggers on clients when a projectile lands on the ground. |
| actionleftmouse    | 2.14 | Triggers on NPCs the player clicks with the left mouse button. |
| actionrightmouse   | 2.14 | Triggers on NPCs the player clicks with the right mouse button. |
| actionmiddlemouse  | 2.14 | Triggers on NPCs the player clicks with the middle mouse button. |
| actiondoublemouse  | 2.14 | Triggers on NPCs the player double-clicks. |
| actionserverstartparams | 2.30 | Triggers on the Control-NPC when a player connects via the `graal://` or `graal3://` browser protocols:<pre>graal://servername/param1,param2,ect...</pre> |
| action... | | Triggers on NPCs that the event touches. |

See: [triggeraction](scripting-gs1-commands.md#triggeraction).

---
## updategani

> introduced: -<br>
> scope: 💻 server<br>
> gs2emu serverside: ✅<br>
> official serverside: ✅<br>
> executed on: 🤖 npc<br>

Special event that gets triggered by the server when an item-class NPC needs to be updated.
For example, the item NPCs created from the "gralats" class will receive this event when the NPC's gralats property is changed.

---
## washit

> introduced: beta 5<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ???<br>
> executed on: 🤖 npc<br>

Triggers when an NPC is hit by [hitnpc](scripting-gs1-commands.md#hitnpc) or [hitobjects](scripting-gs1-commands.md#hitobjects).

On clientside, this will also trigger by a player's sword attack.

---
## waspelt

> introduced: beta 5<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ???<br>
> executed on: 🤖 npc<br>

Triggers when an NPC is hit by a thrown object.

---
## wasshot

#### alt: wasshooted

> introduced: beta 5 (wasshooted), beta 7<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ???<br>
> executed on: 🤖 npc<br>

Triggers when an NPC was shot with an arrow.

Does not trigger for [shoot](scripting-gs1-commands.md#shoot) based projectiles, which trigger `actionprojectile` style events instead.

---
## wasthrown

> introduced: beta 7<br>
> scope: 🧑 💻 client, server<br>
> gs2emu serverside: ✅<br>
> official serverside: ❌<br>
> executed on: 🤖 npc<br>

Triggers when an NPC is thrown by a player.

---
## weaponfired

> introduced: around 1.19 to 1.21<br>
> scope: 🧑 client<br>
> gserver support: ❌ (clientside)<br>
> official support: ❌<br>
> executed on: ⚔️ weapon npc<br>

Triggered on a weapon NPC when the player fires the weapon.
