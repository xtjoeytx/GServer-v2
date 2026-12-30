# Request and Send Text

The modern generation passes messages back and forth between clients, servers, and the hub server, using a text based protocol.  `requestText` passes two parameters, `type` and `option`, to the server.  `sendText` includes a 3rd parameter, `params`.  Both requests receive the same event in reply, `receivetext`.

---
## RequestText
`requesttext type,option;` `requestText(type, option);`

Options wrapped in parentheses are editable.  Otherwise, they are required as-is.

A blank option is an empty string.

| Type            | Option            | Description                                                     |
|-----------------|-------------------|-----------------------------------------------------------------|
| list            |                   | returns the serverlist                                          |
| lister          | checkemailworks   | ???                                                             |
| lister          | getcardsets       | ???                                                             |
| lister          | getgiftitems      | ???                                                             |
| lister          | getglobalcardlog  | ???                                                             |
| lister          | getglobalitemlog  | ???                                                             |
| lister          | getglobalitems    | ???                                                             |
| lister          | getlockcomputer   | returns the lock computer status for the player                 |
| lister          | getsmsoptions     | ???                                                             |
| lister          | playtimes         | returns how long a trial account has left                       |
| lister          | simplelist        | returns a simplified version of the server list                 |
| lister          | subscriptions     | returns a list of subscriptions for the player                  |
| packageinfo     | (str packagename) | returns information about a package file                        |
| pmguildplayers  | (str guildname)   | shows the players wearing the given guild tag in the playerlist |
| pmguilds        |                   | returns a list of the guild tags currently in use               |
| pmserverplayers | (str servername)  | shows the players of a given server in the playerlist           |
| pmservers       |                   | returns a list of public servers (used in the playerlist)       |
| pmunmapguild    | (str guildname)   | hides the players wearing the given guild tag in the playerlist |
| pmunmapserver   | (str servername)  | hides the players of a given server in the playerlist           |
| setghostmode    | (int mode)        | sets the ghost mode for the player                              |
| simplelist      |                   | returns a simplified version of the serverlist                  |
| upgradeinfo     |                   | returns the upgrade information of the current player           |

### Client-RC:

Requires RC permissions, and requires the `clientrc` option to be set to 1 before any other options will work.

| Type             | Option                      | Description                                                       |
|------------------|-----------------------------|-------------------------------------------------------------------|
| clientrc         | (int 1 or 0)                | opens/closes a Client-RC session                                  |
| bantypes         |                             | returns possible ban types                                        |
| class            | (str classname)             | returns the class script of the given class                       |
| classlist        |                             | retrieves the class list from the server                          |
| comments         | (str accountname)           | returns the local comments of the player                          |
| folder           | (str foldername)            | retrieves a list of files in the given folder                     |
| folderconfig     |                             | returns the folder config                                         |
| folders          |                             | retrieves a list of folders accessible to RC                      |
| localbans        |                             | returns a list of local bans                                      |
| nextdbnpcid      |                             | retrieves the next available DB NPC ID                            |
| npc              | (str npcname) / (int npcid) | returns the NPC script of the given DB NPC                        |
| npcflags         | (str npcname) / (int npcid) | returns the flag list of the given DB NPC                         |
| npclist          |                             | retrieves the DB NPC list from the server                         |
| options          |                             | returns the server options                                        |
| playerattributes | (str accountname)           | returns the basic attributes of the given player                  |
| playerchests     | (str accountname)           | returns the chest list of the given player                        |
| playerflags      | (str accountname)           | returns the script flags of the given player                      |
| playerweapons    | (str accountname)           | returns the weapons list of the given player                      |
| rights           | (str accountname)           | returns the local rights of the player                            |
| scripthelp       | (str searchterm)            | searches scripthelp texts for information on commands and objects |
| serverflags      |                             | returns the server flags                                          |
| weapon           | (str weaponname)            | returns the weapon script of the given weapon                     |
| weaponlist       |                             | retrieves the weapon list from the server                         |

---
## SendText
`sendtext type,option,params;` `sendText(type, option, params);`

Params is an array of strings.

An empty params is an empty string.

| Type        | Option                     | Params                                            | Description                                                                              |
|-------------|----------------------------|---------------------------------------------------|------------------------------------------------------------------------------------------|
| irc         | join                       | { str channelname }                               | join channelname                                                                         |
| irc         | list                       |                                                   | gets list of channels: array of {channel,playercount,botscount}                          |
| irc         | login                      | { str nickname }                                  | connects to the IRC using name as the connections nickname.  Clients use - for the name. |
| irc         | logout                     |                                                   | disconnects from the IRC                                                                 |
| irc         | notice                     | { str destination, str message }                  | sends a "notice" message to a channel or user                                            |
| irc         | part                       | { str channelname }                               | leave channelname                                                                        |
| irc         | privmsg                    | { str destination, str message }                  | sends a message to a channel or user                                                     |
| irc         | topic                      | { str channelname, str topic }                    | set the topic for the channel                                                            |
| lister      | activatecardset            | { int cardsetid }                                 | activates the given card set ID                                                          |
| lister      | addbuddy                   | { str accountname }                               | adds the given buddy to the player's buddy list                                          |
| lister      | buddylist                  | { str listname }                                  | ???                                                                                      |
| lister      | buyitem                    | { int itemid }                                    | buys the given item ID                                                                   |
| lister      | checkguildexists           | { str guildname }                                 | returns true or false if the guildname exists                                            |
| lister      | checkinguild               | { str accountname, str guildname}                 | returns the players nick in the guild and the players guildrank                          |
| lister      | checksmscode               | { str code }                                      | checks the given SMS code                                                                |
| lister      | createaccount              | { str email, int licenseAgree 0/1 }               | creates a new account with the given email and license agreement                         |
| lister      | deletebuddy                | { str accountname }                               | deletes the given buddy from the player's buddy list                                     |
| lister      | friendinvitation           | { str name, str email, str language }             | sends a friend invitation to the given name and email with the given language            |
| lister      | getaccountexists           | { str accountname }                               | ???                                                                                      |
| lister      | getitemdescription         | { int itemid }                                    | returns the description of the given item ID                                             |
| lister      | getprofile                 | { str accountname }                               | returns the profile of the given account                                                 |
| lister      | giftinvitation             | { str name, str email, int itemid, str language } | sends a gift invitation to the given name, email, and item ID, with the given language   |
| lister      | opensuperrewards           | 1                                                 | Ads                                                                                      |
| lister      | options                    | {...}                                             | sets the options for the lister service                                                  |
| lister      | setcommunityname           | { str communityname }                             | sets the community name for the player, receives: changedcommunityname,success,message   |
| lister      | setlockcomputer            | 0 or 1                                            | sets the lock computer status for the player, result: lockcomputer,boolSuccess           |
| lister      | setprofile                 | { str accountname }                               | sets the profile of the given account                                                    | 
| lister      | skillsgetfriendssortedjson | { str accountname }                               | ???                                                                                      |
| lister      | staffactivity              | { str accountname }                               | gets the staff activity of a player's account                                            |
| lister      | subscribeitem              | { int itemid }                                    | subscribes to the given item ID                                                          |
| lister      | tradeacceptinvitation      | { int playerid, bool accept }                     | accepts or declines a trade invitation from the given player ID                          |
| lister      | tradeadditem               | { int playerid, int itemid }                      | adds the given item ID to the trade with the given player ID                             |
| lister      | tradecancel                | { int playerid }                                  | cancels the trade with the given player ID                                               |
| lister      | tradeinvitation            | { int playerid }                                  | sends a trade invitation to the given player ID                                          |
| lister      | tradeok                    | { int playerid }                                  | confirms the trade with the given player ID                                              |
| lister      | traderemoveitem            | { int playerid, int itemid }                      | removes the given item ID from the trade with the given player ID                        |
| lister      | unsubscribeitem            | { int itemid }                                    | unsubscribes from the given item ID                                                      |
| lister      | useitem                    | { int itemid }                                    | uses the given item ID                                                                   |
| lister      | verifybuddies              | { int loadFromServer 1/0, int checksum }          | ???                                                                                      |
| syncoptions | distance                   | { int horizontal, int vertical }                  | sets the sync distance for the player                                                    |

### Client-RC

| Type             | Option                               | Params                              | Description                                           |
|------------------|--------------------------------------|-------------------------------------|-------------------------------------------------------|
| adminmessage     | (str playeraccount) / (int playerid) | { str message, ... }                | sends an admin message to a player                    |
| class            | (str classname)                      | { str lines, ... }                  | sets the class script of the given class              |
| comments         | (str accountname)                    | { str lines, ... }                  | sets the local comments of the player                 |
| deleteclass      | (str classname)                      |                                     | deletes the given class                               |
| deletenpc        | (str npcname)                        |                                     | deletes the given DB NPC                              |
| deleteweapon     | (str weaponname)                     |                                     | deletes the given weapon                              |
| disconnect       | (str playeraccount) / (int playerid) | { str message, ... }                | disconnects the given player ID                       |
| folderconfig     |                                      | { str lines, ... }                  | sets the folder config                                |
| npc              | (str npcname) / (int npcid)          |                                     | sets the NPC script of the given DB NPC               |
| npcflags         | (str npcname) / (int npcid)          |                                     | sets the flag list of the given DB NPC                |
| options          |                                      | {...}                               | sets the server options                               |
| playerattributes | (str accountname)                    | {...}                               | sets the basic attributes of the given player         |
| playerchests     | (str accountname)                    | {...}                               | sets the chest list of the given player               |
| playerflags      | (str accountname)                    | {...}                               | sets the script flags of the given player             |
| playerweapons    | (str accountname)                    | {...}                               | sets the player's weapons                             |
| reset            | (str account)                        | ?                                   | resets the given player account                       |
| resetnpc         | (str npcname) / (int npcid)          |                                     | resets the given DB NPC                               |
| rights           | (str accountname)                    | {...}                               | sets the local rights of the player                   |
| serverflags      |                                      | {...}                               | sets the server flags                                 |
| weapon           | (str weaponname)                     | { str lines, ... }                  | sets the weapon script of the given weapon            |
| lister           | getaccountlist                       | { str accountname, str searchterm } | returns a list of accounts matching the search term   |
| lister           | addaccount                           | { str lines, ... }                  | adds a new account to the server                      |
| lister           | setaccount                           | { str lines, ... }                  | sets the account information for the given account    |
| lister           | getaccount                           | { str accountname }                 | returns the account information for the given account |
| lister           | getbanhistory                        | { str accountname }                 | gets the ban history of a player's account            |
| lister           | setban                               | { str accountname, ... str lines }  | sets the ban information for the given account        |
| lister           | getbanbyid                           | { int playerId }                    | gets the ban information for the given player ID      |
| lister           | getban                               | { str accountname }                 | gets the ban information for the given account        |

##### addaccount / setaccount options
`option=value`

| Option      | Value                   |
|-------------|-------------------------|
| account     | { str accountname }     |
| adminlevel  | 0-4                     |
| adminworlds | { str worldnames, ... } |
| banreason   | { str reason, ... }     |
| blocked     | 0 or 1                  |
| email       | { str emailaddress }    |
| iprange     | { str iprange, ... }    |
| onlyload    | 0 or 1                  |
| password    | { str password }        |

##### setban options
`option=value`

| Option      | Value             |
|-------------|-------------------|
| world       | "local" or "all"  |
| reason      | { str reason }    |
| bantype     | { str bantype }   |
| banned      | 0 or 1            |
| releasetime | { int timestamp } |
