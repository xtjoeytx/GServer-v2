# GS2Emu NPC-Server

## What is it?

The NPC-Server manages NPCs and executes serverside scripts.
When an NPC-Server is enabled, many clientside features are disabled.
The game becomes more server-authoritative.

## How to enable

Set the following option in the `serveroptions.txt` file:

    serverside = true

## Requirements

Classic servers may not use an NPC-Server.  Only newmain servers and beyond are supported.
Make sure the server generation is set appropriately in the `serveroptions.txt` file:

    generation = newmain

See: [server.md](server.md#server-generation) for more information about server generations.

## Script languages

The following languages are supported:

    gs1
        [Clientside] Clients version 5.007 and earlier.
        [Serverside] Any client version.
    gs2
        [Clientside] Clients version 4 and later.
        [Serverside] N/A

- [GS1 reference](npcserver-gs1.md)
- GS2 reference

## Client behavior changes

When the NPC-Server is enabled, the client will no longer send NPC property updates.

## Server behavior changes

The server will take over processing of level signs and links.
It will also start to keep track of level objects, such as arrows, bombs, items, etc, for use in serverside scripts.
Various client requests will also be rejected.

The following changes will be made to how the server responds to client requests:

- NPC property edits are ignored.
- New NPCs (via `putnpc`) are ignored.
- Deleting NPCs is ignored.
- Only `client.` flags will be accepted from players (`server.` flag changes will be ignored).
- Items a player spawns will be taken from the player's inventory (under the assumption the player dropped the item).
- Clientside `toweapons` is ignored.
- Various player property updates from the client are ignored (`maxpower`, `rupees`, `glovepower`, `swordpower`, `shieldpower`, `mp`, `ap`, `kills`, `deaths`, `rating`).

Any of the above should be handled by serverside scripts.

## Options

The following options are available in the `serveroptions.txt` file:

    clientsidesigns = false
        Disables serverside handling of signs if true.
    clientsidelinks = false
        Disables serverside handling of level links if true.
    runallscriptevents = false
        By default, NPCs will only respond to script events referenced in their scripts.  If true, the NPC will respond to all events.
    sleepwhennoplayers = true
        If true, the NPC-Server will not process scripts when there are no players connected.
    default_scriptengine = gs1
        Sets the default script engine for all scripts.
    default_scriptengine_client = gs1
        Sets the default script engine for clientside scripts.
    default_scriptengine_server = gs1
        Sets the default script engine for serverside scripts.

---
# Serverside NPC programming

Inside a script, anything above the `//#CLIENTSIDE` separator is serverside.
The serverside script does not have access to all of the commands and events that clientside scripts can use.
Things like `putleaps` or `seteffectmode` are only visible on the client, so you need to issue those commands from the clientside script, same with events like `weaponfired`.

### Communicating with a serverside script

In order to communicate with the serverside portion of a script, you must make use of the `triggeraction` command.

    triggeraction x,y,dig,;
    triggeraction 0,0,serverside,Shovel,;
    triggeraction 0,0,servernpc,DatabaseNPCName,;
    triggeraction 0,0,serverwhatever,;

In the first case, a "dig" action will be triggered at the (x, y) location of the level.  Any NPC at those coordinates will get an `actiondig` event, including the NPC itself that issued the action.

In the second case, the serverside script of the "Shovel" weapon will get triggered.  The shovel weapon will get an `actionserverside` event.

In the third case, the serverside script of the database NPC with the name "DatabaseNPCName" will get triggered.  The NPC will get an `actionserverside` event.

In the fourth case, the Control-NPC will get an `actionserverwhatever` event.

So, for a level NPC without a name, you would use the first case to trigger its own serverside script.
To talk to the Control-NPC, you would use the fourth case; any action that starts with `server` and is not `serverside` or `servernpc` will be sent to the Control-NPC.

### Communicating with a clientside script

It is not easy to communicate with an NPC's clientside script.
The client will not process any `triggeraction` events that did not originate from the client itself, so you can't trigger the NPC's clientside script directly.
Hacks can be done using the `shoot` command, but that is not recommended; instead, you should rewrite scripts to communicate in the other direction.

One exception to this is the ability to `triggeraction` a client's weapon script:

    triggeraction 0,0,clientside,weapon name,params;

The weapon's clientside code can listen for the `actionclientside` event.
This was introduced in the 2.21 client, so it won't work for any versions prior to that.

### Collision detection

In order for serverside collision detection to work, you must provide an NPC with a shape:

    if (created) { setshape 1,32,32; }

That will set the width and height of the NPC to 32 pixels.  This will enable collision detection and let events such as `playertouchsme` and `exploded` work.
NPCs that use the `showcharacter;` command will get a normal player's collision box.
Triggeractions will also hit within the collision bounds of an NPC rather than at the exact coordinates.

### Script classes

Script classes are used to modularize code.
By issuing a `join` command in the serverside script, the class is joined to the script.
Events are called on the NPC or weapon script, then the event is passed to all joined classes.
Since the joined classes are separate script execution contexts, unprefixed variables (like `i`) are local only to the class.
If you want to make a variable accessible to both the NPC's main script and the class, use the `this.` prefix to assign the variable to the NPC itself.

### Level item NPCs

If a class exists that matches the name of any default item (with the exception of "gralats" which matches green, blue, red, and gold gralats),
then the server will prevent the item from dropping and instead create a new level NPC that joins against the class.

Gralats, arrows, bombs, darts, and hearts will stack with nearby NPCs of the same type.

> Item class names: `gralats`, `bombs`, `darts`, `heart`, `glove1`, `bow`, `bomb`, `shield`, `sword`, `fullheart`, `superbomb`, `battleaxe`, `goldensword`, `mirrorshield`, `glove2`, `lizardshield`, `lizardsword`, `fireball`, `fireblast`, `nukeshot`, `joltbomb`, and `spinattack`.

### Timeouts

Serverside timeouts are limited to 0.1 seconds, unlike clientside timeouts which have 0.05 second resolution.

### Variables

A `flag` is a string value that is set by `set` or `setstring`.
A `var` is a numeric value that is assigned by normal variable assignment.
Clients and serverside scripts only share `flags` that are prefixed with `client.`, `clientr.`, and `serverr.`

Additionally, there are three special prefixes: `thiso.`, `cliento.`, and `clientro.`
When using the `with()` statement to access a different NPC or player in serverside script, the `this.`, `client.`, and `clientr.` variables point to the accessed NPC or player.
The `thiso.`, `cliento.`, and `clientro.` prefixes will let you access variables linked to the original NPC or player.

Variable prefixes:

    client.flag - stored on the player account and writable by the client
    clientr.flag - stored on the player account and read-only by the client
    local.flag - stored on the npc
    local.var - stored on the npc
    server.flag - stored on the server and NOT sent to the client (this differs from classic mode)
    serverr.flag - stored on the server and read-only by the client
    level.flag - stored on the level
    level.var - stored on the level
    this.flag - stored on the npc
    this.var - stored on the npc
    flag - stored on the player account
    var - stored in the script execution context (not visible to joined classes)

### Serverside sword hits

The [washit](scripting-gs1-events.md#washit) event traditionally only triggered for the [hitobjects](scripting-gs1-commands.md#hitobjects) command on the server,
since the `sword.gani` animation could be altered with the [replaceani](scripting-gs1-commands.md#replaceani) command.

By making use of the `playerswordganis` server option, a list of sword attack animations can be provided to the server,
allowing hits to trigger the [washit](scripting-gs1-events.md) event.

Additionally, you can emulate sword hits using the [hitobjects](scripting-gs1-commands.md#hitobjects) command manually.
To do that, make a system weapon that does the following:

```
//#CLIENTSIDE
if (created) {
  this.hitlocx = {1,2, -1,-1, 1,2, 4,4};
  this.hitlocy = {-1,-1, 1,2, 4,4, 1,2};
  this.wait = 0;
}
if (keypressed && keydown(5) && this.wait == 0) {
  this.p = playerswordpower;
  hitobjects this.p,playerx+this.hitlocx[playerdir*2],playery+0.5+this.hitlocy[playerdir*2];
  hitobjects this.p,playerx+this.hitlocx[playerdir*2+1],playery+0.5+this.hitlocy[playerdir*2+1];
  timeout = 0.05;
}
if (timeout) {
  if (!keydown(5))
    this.wait = 0;
  else timeout = 0.05;
}
```

This script will trigger sword attacks at the same exact locations the client would trigger them.

### IRC bots

On modern servers, Control-NPCs can be used to create IRC bots that connect to the hub server and provide global chat channels.  Since chat channels disappear once every player leaves it, the Control-NPC can keep it open and provide a persistent chat channel for players to use.

```
GRNPC001
NAME IRC-Control
ID 11000
TYPE CONTROL
NPCSCRIPT
//#GS1
if (serverlisterconnect) {
  sendtext irc,logout,;
  sendtext irc,login,Control Bot;
  sendtext irc,join,##my-server;
}
if (receivetext) {
  if (strequals(#p(0),irc)) {
    if (strequals(#p(1),privmsg) && !strequals(#p(2),Control Bot))
      sendtext irc,privmsg,"##my-server","You said: #p(4)";
  }
}
NPCSCRIPTEND
```

In this example, when the server connects to the hub, it will log the control bot out of IRC and back in, using the nickname of `Control Bot`.  It will then join the `#my-server` channel (remember to use two `##` to escape the `#` character).

It listens to any text messages coming its way and, if it is an IRC privmsg that the NPC did not send, it echoes the contents back to the channel.

For more information about text messages, see: [request and sendText](scripting-request-send-text.md).
