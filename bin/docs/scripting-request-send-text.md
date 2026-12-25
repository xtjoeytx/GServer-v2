# Request and Send Text

The modern generation passes messages back and forth between clients, servers, and the hub server, using a text based protocol.  `requestText` passes two parameters, `type` and `option`, to the server.  `sendText` includes a 3rd parameter, `params`.  Both requests receive the same event in reply, `receivetext`.

---
## RequestText
`requesttext type,option;` `requestText(type, option);`

Options wrapped in parentheses are editable.  Otherwise, they are required as-is.

| Type             | Option              | Description                                                                                           |
|------------------|---------------------|-------------------------------------------------------------------------------------------------------|
| clientrc         | (1 or 0)            | opens/closes a Client-RC session (only works if you have admin rights set up correctly on the server) |
| list             | ""                  | returns the serverlist (Tested, Does not work with normal scripts)                                    |
| simplelist       | ""                  | returns a simplified version of the serverlist (Tested, Does not work with normal scripts)            |
| upgradeinfo      | ""                  | returns the upgrade information of the current player                                                 |
| bantypes         | ""                  | returns possible ban types (Client-RC)                                                                |
| localbans        | ""                  | returns a list of local bans (Client-RC)                                                              |
| pmservers        | ""                  | returns a list of public servers (used in the playerlist)                                             |
| pmserverplayers  | (servername)        | shows the players of a given server in the playerlist                                                 |
| pmunmapserver    | (servername)        | hides the players of a given server in the playerlist                                                 |
| pmguilds         | ""                  | returns a list of the guild tags currently in use                                                     |
| pmguildplayers   | (guildname)         | shows the players wearing the given guild tag in the playerlist                                       |
| pmunmapguild     | (guildname)         | hides the players wearing the given guild tag in the playerlist                                       |
| weaponlist       | ""                  | retrieves the weapon list from the server (Client-RC)                                                 |
| classlist        | ""                  | retrieves the class list from the server (Client-RC)                                                  |
| npclist          | ""                  | retrieves the DB NPC list from the server (Client-RC)                                                 |
| weapon           | (weaponname)        | returns the weapon script of the given weapon (Client-RC)                                             |
| class            | (classname)         | returns the class script of the given class (Client-RC)                                               |
| npc              | (npcname) / (npcid) | returns the NPC script of the given DB NPC (Client-RC)                                                |
| npcflags         | (npcname) / (npcid) | returns the flag list of the given DB NPC (Client-RC)                                                 |
| options          | ""                  | returns the server options (Client-RC)                                                                |
| folderconfig     | ""                  | returns the folder config (Client-RC)                                                                 |
| serverflags      | ""                  | returns the server flags (Client-RC)                                                                  |
| folders          | ""                  | retrieves a list of folders accessible to RC (Client-RC)                                              |
| folder           | (foldername)        | retrieves a list of files in the given folder (Client-RC)                                             |
| rights           | (accountname)       | returns the local rights of the player (Client-RC)                                                    |
| comments         | (accountname)       | returns the local comments of the player (Client-RC)                                                  |
| playerflags      | (accountname)       | returns the script flags of the given player (Client-RC)                                              |
| playerweapons    | (accountname)       | returns the weapons list of the given player (Client-RC)                                              |
| playerchests     | (accountname)       | returns the chest list of the given player (Client-RC)                                                |
| playerattributes | (accountname)       | returns the basic attributes of the given player (Client-RC)                                          |
| nextdbnpcid      | ""                  | retrieves the next available DB NPC ID (Client-RC)                                                    |
| scripthelp       | (searchterm)        | searches scripthelp texts for information on commands and objects (Client-RC)                         |
| playerweapons    | (accountname)       | returns the weapons list of the given player (Client-RC)                                              |
| lister           | subscriptions       | returns a list of subscriptions for the player                                                        |
| lister           | getlockcomputer     | returns the lock computer status for the player                                                       |

---
## SendText
`sendtext type,option,params;` `sendText(type, option, params);

| Type             | Option                                    | Params                                              | Description                                                                              |
|------------------|-------------------------------------------|-----------------------------------------------------|------------------------------------------------------------------------------------------|
| weapon           | (weaponname)                              | lines                                               | sets the weapon script of the given weapon (Client-RC)                                   |
| class            | (classname)                               | lines                                               | sets the class script of the given class (Client-RC)                                     |
| npc              | (npcname) / (npcid)                       | sets the NPC script of the given DB NPC (Client-RC) |
| npcflags         | (npcname) / (npcid)                       | sets the flag list of the given DB NPC (Client-RC)  |
| options          | ""                                        | lines                                               | sets the server options (Client-RC)                                                      |
| folderconfig     | ""                                        | lines                                               | sets the folder config (Client-RC)                                                       |
| serverflags      | ""                                        | lines                                               | sets the server flags (Client-RC)                                                        |
| rights           | (accountname)                             | lines                                               | sets the local rights of the player (Client-RC)                                          |
| comments         | (accountname)                             | lines                                               | sets the local comments of the player (Client-RC)                                        |
| playerflags      | (accountname)                             | lines                                               | sets the script flags of the given player (Client-RC)                                    |
| playerweapons    | (accountname)                             | lines                                               | sets the weapons list of the given player (Client-RC)                                    |
| playerchests     | (accountname)                             | lines                                               | sets the chest list of the given player (Client-RC)                                      |
| playerattributes | (accountname)                             | lines                                               | sets the basic attributes of the given player (Client-RC)                                |
| playerweapons    | (accountname)                             | lines                                               | sets the player's weapons                                                                |
| adminmessage     | (playerid)                                | lines                                               | sends an admin message to a player (Client-RC)                                           |
| disconnect       | (playerid)                                | lines                                               | disconnects the given player ID (Client-RC)                                              |
| resetnpc         | (npcname) / (npcid)                       | resets the given DB NPC (Client-RC)                 |
| reset            | (account)                                 | ?                                                   | resets the given player account (Client-RC)                                              |
| deleteweapon     | (weaponname)                              | ""                                                  | deletes the given weapon (Client-RC)                                                     |
| deleteclass      | (classname)                               | ""                                                  | deletes the given class (Client-RC)                                                      |
| deletenpc        | (npcname)                                 | ""                                                  | deletes the given DB NPC (Client-RC)                                                     |
| lister           | getaccountexists                          | (accountname)                                       | ???                                                                                      |
| lister           | getbanhistory                             | (accountname)                                       | gets the ban history of a player's account                                               |
| lister           | staffactivity                             | (accountname)                                       | gets the staff activity of a player's account                                            |
| lister           | checkinguild                              | (accountname, guildname)                            | returns the players nick in the guild and the players guildrank                          |
| lister           | checkguildexists                          | (guildname)                                         | returns true or false if the guildname exists                                            |
| lister           | getprofile                                | (account)                                           | returns the profile of the given account                                                 |
| lister           | options                                   | (globalpms=true, buddytracking=true)                | sets the options for the lister service                                                  |
| lister           | verifybuddies                             | (1, 2147483647)                                     | 1 to int32_max?                                                                          |
| irc              | list                                      | ""                                                  | gets list of channels: array of {channel,playercount,botscount}                          |
| irc              | login                                     | (nickname)                                          | connects to the IRC using name as the connections nickname.  Clients use - for the name. |
| irc              | logout                                    | ""                                                  | disconnects from the IRC                                                                 |
| irc              | privmsg, { str destination, str message } | sends a message to a channel or user                |
| irc              | notice                                    | { str destination, str message }                    | sends a "notice" message to a channel or user                                            |
| irc              | join                                      | (channelname)                                       | join channelname                                                                         |
| irc              | part                                      | (channelname)                                       | leave channelname                                                                        |
| irc              | topic                                     | { str channelname, str topic }                      | set the topic for the channel                                                            |
| syncoptions      | distance                                  | {horizontal, vertical}                              | sets the sync distance for the player                                                    |
