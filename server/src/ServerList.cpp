#include <algorithm>
#include <cassert>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <format>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include <CSocket.h>

#include <CEncryption.h>
#include <CString.h>
#include <IEnums.h>
#include <IUtil.h>

#include <IConfig.h>

#include <Server.h>
#include <ServerList.h>
#include <filesystem/FileSystem.h>
#include <filesystem/FileSystemTypes.h>
#include <npcserver/NPCServer.h>
#include <object/Player.h>
#include <player/PlayerClient.h>
#include <player/PlayerProps.h>
#include <scripting/ScriptTypes.h>
#include <utilities/CommonTypes.h>
#include <utilities/Log.h>
#include <utilities/PropertySerializers.h>
#include <utilities/StringUtils.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

using defaultProfileType = std::tuple<std::string_view, std::string_view, std::string_view>;
constexpr std::array<defaultProfileType, 8> defaultProfileVars {
	std::make_tuple("playerkills"sv, "Kills:"sv, "kills"sv),
	{"playerdeaths"sv, "Deaths:"sv, "deaths"sv},
	{"playerfullhearts"sv, "Maxpower"sv, "maxpower"sv},
	{"playerrating"sv, "Rating"sv, "rating"sv},
	{"playerap"sv, "Alignment"sv, "alignment"sv},
	{"playerrupees"sv, "Gralat"sv, "gelat"sv},
	{"playerswordpower"sv, "Swordpower"sv, "swordpower"sv},
	{"canspin"sv, "Spin"sv, "spin"sv},
};

static std::string collectProfileValue(const PlayerPtr& player, const std::string_view profileVar, const size_t variableIndex)
{
	if (player == nullptr || profileVar.empty())
		return std::string{};

	std::string_view caption{};
	std::string_view value{};

	// key=value
	if (const auto sep = profileVar.find('='); sep != std::string::npos)
	{
		caption = string::trim(profileVar.substr(0, profileVar.find('=')));
		value = string::trim(profileVar.substr(sep + 1));

		// Send an empty space instead of nothing.
		if (caption.empty())
			caption = " "sv;
	}
	// value
	else
	{
		value = string::trim(profileVar);

		// Check for default variables.
		size_t i = 0;
		for (; i < defaultProfileVars.size(); ++i)
		{
			if (const auto& [defaultValue, defaultCaption, convertedCaption] = defaultProfileVars[i]; value == defaultValue)
			{
				// Default keys follow a pre-set order.
				// If we've deviated from the order, start writing the converted caption.
				caption = (i == variableIndex - 1) ? ""sv : convertedCaption;
				break;
			}
		}

		// Otherwise, use the variable name.
		if (i >= 8 && caption.empty())
			caption = value;
	}

	const auto collectValue = [&player](const std::string_view val) -> std::string
	{
		// Built-in values.
		if (string::equalsi(val, "playerkills"sv))
			return string::to_string(player->account.kills);
		if (string::equalsi(val, "playerdeaths"sv))
			return string::to_string(player->account.deaths);
		if (string::equalsi(val, "playerfullhearts"sv))
			return string::to_string(player->getProp<PlayerProp::FULLHEARTS>().value);
		if (string::equalsi(val, "playerrating"sv))
		{
			const auto rating = player->getProp<PlayerProp::RATING>();
			return std::format("{}/{}", static_cast<uint16_t>(rating.rating), static_cast<uint16_t>(rating.deviation));
		}
		if (string::equalsi(val, "playerap"sv))
			return string::to_string(player->getProp<PlayerProp::ALIGNMENT>().value);
		if (string::equalsi(val, "playerrupees"sv))
			return string::to_string(player->getProp<PlayerProp::GRALATS2>().value);
		if (string::equalsi(val, "playerswordpower"sv))
			return string::to_string(player->getProp<PlayerProp::SWORDIMAGE>().power.value_or(1));
		if (string::equalsi(val, "canspin"sv))
			return (player->getProp<PlayerProp::STATUS>().value & PLSTATUS_HASSPIN) ? "true" : "false";
		if (string::equalsi(val, "playerhearts"sv))
		{
			const auto power = player->getProp<PlayerProp::HALFHEARTS>().value;
			return std::format("{}{}", power / 2, (power % 2 == 1 ? ".5" : ""));
		}
		if (string::equalsi(val, "playerdarts"sv))
			return string::to_string(player->getProp<PlayerProp::ARROWS>().value);
		if (string::equalsi(val, "playerbombs"sv))
			return string::to_string(player->getProp<PlayerProp::BOMBS>().value);
		if (string::equalsi(val, "playermp"sv))
			return string::to_string(player->getProp<PlayerProp::MAGICPOINTS>().value);
		if (string::equalsi(val, "playershieldpower"sv))
			return string::to_string(player->getProp<PlayerProp::SHIELDIMAGE>().power.value_or(1));
		if (string::equalsi(val, "playerglovepower"sv))
			return string::to_string(player->getProp<PlayerProp::GLOVEPOWER>().value);

		const auto arraySep = val.find('{');
		const auto flagName = val.substr(0, arraySep);
		if (const auto flag = player->account.variables.get(flagName).lock(); flag != nullptr && flag->has<std::string>())
		{
			if (arraySep == std::string_view::npos)
				return flag->value.getCopy<std::string>().value_or(""s);

			// We have an array, so find the index.
			// Arrays are non-standard, but Joey desired them so much he added these in a long time ago.
			const auto arrayEnd = val.find('}', arraySep);
			const auto arrayIndex = string::toNumber<size_t>(val.substr(arraySep + 1, arrayEnd - arraySep - 1));

			// Get the value and find the string at the index position.
			const auto& flagValue = flag->value.get<std::string>()->get();
			if (const auto values = string::fromCSV(flagValue); !values.empty() && arrayIndex < values.size())
				return values.at(arrayIndex);
		}

		// Failed to find anything, so return empty;
		return std::string{};
	};

	// Grab values.
	const auto strValue = collectValue(value);

	// Add to profile string.
	if (caption.empty())
		return strValue;
	return std::format("{}={}", caption, strValue);
};

/*
	Pointer-Functions for Packets
*/
bool ServerList::created = false;
typedef void (ServerList::*TSLSock)(CString&);
static std::vector<TSLSock> TSLFunc(256, &ServerList::msgSVI_NULL);

void ServerList::createFunctions()
{
	if (ServerList::created)
		return;

	// now set non-nulls
	TSLFunc[SVI_VERIACC] = &ServerList::msgSVI_VERIACC;
	TSLFunc[SVI_VERIGUILD] = &ServerList::msgSVI_VERIGUILD;
	TSLFunc[SVI_FILESTART] = &ServerList::msgSVI_FILESTART;
	TSLFunc[SVI_FILEDATA] = &ServerList::msgSVI_FILEDATA;
	TSLFunc[SVI_FILEEND] = &ServerList::msgSVI_FILEEND;
	TSLFunc[SVI_VERSIONOLD] = &ServerList::msgSVI_VERSIONOLD;
	TSLFunc[SVI_VERSIONCURRENT] = &ServerList::msgSVI_VERSIONCURRENT;
	TSLFunc[SVI_PROFILE] = &ServerList::msgSVI_PROFILE;
	TSLFunc[SVI_ERRMSG] = &ServerList::msgSVI_ERRMSG;
	TSLFunc[SVI_VERIACC2] = &ServerList::msgSVI_VERIACC2;
	TSLFunc[SVI_FILESTART2] = &ServerList::msgSVI_FILESTART2;
	TSLFunc[SVI_FILEDATA2] = &ServerList::msgSVI_FILEDATA2;
	TSLFunc[SVI_FILEEND2] = &ServerList::msgSVI_FILEEND2;
	TSLFunc[SVI_PING] = &ServerList::msgSVI_PING;
	TSLFunc[SVI_RAWDATA] = &ServerList::msgSVI_RAWDATA;
	TSLFunc[SVI_FILESTART3] = &ServerList::msgSVI_FILESTART3;
	TSLFunc[SVI_FILEDATA3] = &ServerList::msgSVI_FILEDATA3;
	TSLFunc[SVI_FILEEND3] = &ServerList::msgSVI_FILEEND3;
	TSLFunc[SVI_SERVERINFO] = &ServerList::msgSVI_SERVERINFO;
	TSLFunc[SVI_REQUESTTEXT] = &ServerList::msgSVI_REQUESTTEXT;
	TSLFunc[SVI_SENDTEXT] = &ServerList::msgSVI_SENDTEXT;
	TSLFunc[SVI_PMPLAYER] = &ServerList::msgSVI_PMPLAYER;
	TSLFunc[SVI_ASSIGNPCID] = &ServerList::msgSVI_ASSIGNPCID;
	TSLFunc[SVI_RECEIVETEXT] = &ServerList::msgSVI_RECEIVETEXT;
	TSLFunc[SVI_REGISTERV4REPLY] = &ServerList::msgSVI_REGISTERV4REPLY;

	// Finished
	ServerList::created = true;
}

/*
	Constructor - Deconstructor
*/
ServerList::ServerList()
	: m_fileQueue(&m_socket)
{
	m_socket.setProtocol(SOCKET_PROTOCOL_TCP);
	m_socket.setType(SOCKET_TYPE_CLIENT);
	m_socket.setDescription("listserver");

	m_server = BabyDI::Get<Server>();
	m_lastData = m_lastTimer = m_nextConnectionAttempt = m_lastPingTime = precise_clock::now();

	// Create Functions
	if (!ServerList::created)
		ServerList::createFunctions();
}

/*
	Socket-Control Functions
*/
bool ServerList::getConnected() const
{
	return (m_socket.getState() == SOCKET_STATE_CONNECTED);
}

bool ServerList::onRecv()
{
	// Grab the data from the socket and put it into our receive buffer.
	unsigned int size = 0;
	const char* data = m_socket.getData(&size);
	if (size != 0)
		m_readBuffer.write(data, static_cast<int>(size));
	else if (m_socket.getState() == SOCKET_STATE_DISCONNECTED)
		return false;

	main();

	return true;
}

bool ServerList::onSend()
{
	m_fileQueue.sendCompress();
	return true;
}

bool ServerList::canRecv()
{
	if (m_socket.getState() == SOCKET_STATE_DISCONNECTED) return false;
	return true;
}

void ServerList::onUnregister()
{
	log::printLine(log::server, "{} - Disconnected.", m_socket.getDescription());
}

bool ServerList::main(const precise_clock::time_point time)
{
	if (!getConnected())
		return false;

	m_readBuffer.setRead(0);

	// New data.
	if (m_readBuffer.length() > 1)
		m_lastData = time;

	// parse data
	while (m_readBuffer.length() > 1)
	{
		// packet length
		const auto len = static_cast<unsigned short>(m_readBuffer.readShort());
		if (static_cast<unsigned int>(len) > static_cast<unsigned int>(m_readBuffer.length()) - 2)
			break;

		// decompress packet
		CString unBuffer = m_readBuffer.readChars(len);
		m_readBuffer.removeI(0, len + 2);
		unBuffer.zuncompressI();

		// well theres your buffer
		if (!parsePacket(unBuffer))
			return false;
	}

	m_server->getSocketManager().updateSingle(this, false, true);

	return getConnected();
}

// Called every second by Server
bool ServerList::doTimedEvents(const precise_clock::time_point time)
{
	m_lastTimer = time;

	const bool isConnected = getConnected();

	// Send a keep-alive packet every 60 seconds.
	// We send SVO_SETIP rather than SVO_PING because SVO_PING is actually a PONG, and the listserver uses the time between SVI_PING and SVO_PING to determine latency.
	// Sending the IP again is a safe keep-alive packet.
	if (isConnected && timeDifference<std::chrono::seconds, precise_clock>(m_lastPingTime, time) >= 60s)
	{
		m_lastPingTime = time;

		const auto& settings = m_server->getSettings();
		const CString ip(settings.get<std::string>("serverip").value_or("AUTO"s));
		sendPacket(CString() >> (char)SVO_SETIP >> (char)ip.length() << ip, true);
	}

	// Reconnect to the listserver, with connection backoff to prevent a flood of connections
	if (!isConnected)
	{
		if (timePassed<precise_clock>(m_lastTimer, m_nextConnectionAttempt))
		{
			if (!connectServer())
			{
				if (m_connectionAttempts < 8)
					m_connectionAttempts += 1;

				const auto waitTime = std::min(static_cast<uint32_t>(std::pow(2u, m_connectionAttempts)), 300u);
				m_nextConnectionAttempt = m_lastTimer + std::chrono::seconds(waitTime);
			}
			else
				m_connectionAttempts = 0;
		}
	}

	return true;
}

bool ServerList::connectServer()
{
	const auto& settings = m_server->getSettings();

	if (getConnected())
		return true;

	log::printLine(log::server, "Initializing {} socket.", m_socket.getDescription());

	// Initialize the socket
	if (m_socket.init(settings.get<std::string>("listip").value_or(""s).c_str(), settings.get<std::string>("listport").value_or(""s).c_str()) != 0)
	{
		log::printLine(log::server, "[Error] Could not initialize {} socket.", m_socket.getDescription());
		return false;
	}

	// Connect to Server
	if (m_socket.connect() != 0)
	{
		log::printLine(log::server, "[Error] Could not connect {} socket.", m_socket.getDescription());
		return false;
	}

	m_server->getSocketManager().registerSocket((CSocketStub*)this);
	log::printLine(log::server, "{} - Connected to {}:{}.", m_socket.getDescription(), m_socket.getRemoteIp(), m_socket.getRemotePort());

	// Get Some Stuff
	const CString name(settings.get<std::string>("name").value_or(""s));
	const CString desc(settings.get<std::string>("description").value_or(""s));
	const CString language(settings.get<std::string>("language").value_or("English"s));
	const CString version(APP_VERSION);
	const CString url(settings.get<std::string>("url").value_or("https://www.graal.in/"s));
	const CString ip(settings.get<std::string>("serverip").value_or("AUTO"s));
	const CString port(settings.get<std::string>("serverport").value_or("14900"s));
	CString localip(settings.get<std::string>("localip").value_or(""s));

	// Grab the local ip.
	if (localip.isEmpty() || localip == "AUTO")
		localip = CSocket::getLocalIp();
	if (localip == "127.0.1.1" || localip == "127.0.0.1")
	{
		log::printLine(log::server, "** [WARNING] Socket returned {} for its local ip!  Not sending local ip to serverlist.", localip);
		localip.clear();
	}

	// Some packets were being queued up from the server before we were connected, and would spam the serverlist upon connection.
	// Clearing the outgoing buffer upon connection.
	m_fileQueue.clearBuffers();

	// Use the new protocol for communicating with the listserver
	m_fileQueue.setCodec(EncryptionGeneration::GEN_1, 0);
	sendPacket(CString() >> (char)SVO_REGISTERV3 << version, true);
	m_fileQueue.setCodec(EncryptionGeneration::GEN_2, 0);

	// Send before SVO_NEWSERVER or else we will get an incorrect name.
	const auto& adminsettings = m_server->getAdminSettings();
	sendPacket(CString() >> (char)SVO_SERVERHQPASS << adminsettings.get<std::string>("hq_password").value_or(""s));

	// Send server info.
	sendPacket(CString() >> (char)SVO_NEWSERVER >> (char)name.length() << name >> (char)desc.length() << desc >> (char)language.length() << language >> (char)version.length() << version >> (char)url.length() << url >> (char)ip.length() << ip >> (char)port.length() << port >> (char)localip.length() << localip);

	// Set the level now.
	if (m_server->getSettings().get<bool>("onlystaff").value_or(false))
		sendPacket(CString() >> (char)SVO_SERVERHQLEVEL >> (char)0);
	else
		sendPacket(CString() >> (char)SVO_SERVERHQLEVEL >> (char)adminsettings.get<int>("hq_level").value_or(1));

	sendVersionConfig();

	// Send Players
	sendPlayers();

	// Set the ping time so we start pings 60 seconds from now.
	m_lastPingTime = m_server->getFrameStartTimeHighPrecision();

	// If we have an NPC-Server, issue the serverlisterconnect event.
	if (m_server->hasNPCServer())
		m_server->getNPCServer()->addEventToControlNPC(ScriptEventType::SERVERLISTERCONNECT, source::FromServer());

	// Return Connection-Status
	return getConnected();
}

void ServerList::sendVersionConfig()
{
	if (!getConnected())
		return;

	// Send allowed versions to the listserver
	CString versionNames;
	for (const auto& version : m_server->getAllowedVersions())
	{
		if (!versionNames.isEmpty())
			versionNames << ",";

		versionNames << version.gtokenize();
	}

	sendTextLegacy("Listserver", "settings", "allowedversions", versionNames.toStringView());
}

void ServerList::sendPacket(const CString& pPacket, const bool sendNow)
{
	// empty buffer?
	if (pPacket.isEmpty())
		return;

	// append buffer
	m_fileQueue.addPacket(PacketQueue::NORMAL, pPacket);

	// send buffer now?
	if (sendNow)
		m_fileQueue.sendCompress();
}

/*
	Altering Player Information
*/
void ServerList::addPlayer(const std::shared_ptr<Player>& player)
{
	assert(player != nullptr);

	if (player->isNC())
		return;

	CString dataPacket;
	dataPacket >> (char)SVO_PLYRADD >> (short)player->getId() >> (char)player->getType();
	dataPacket >> (char)PlayerProp::ACCOUNTNAME << player->getProp<PlayerProp::ACCOUNTNAME>().serialize();
	dataPacket >> (char)PlayerProp::NICKNAME << player->getProp<PlayerProp::NICKNAME>().serialize();
	dataPacket >> (char)PlayerProp::HEADIMAGE << player->getProp<PlayerProp::HEADIMAGE>().serialize();
	dataPacket >> (char)PlayerProp::X << player->getProp<PlayerProp::X>().serialize();
	dataPacket >> (char)PlayerProp::Y << player->getProp<PlayerProp::Y>().serialize();
	dataPacket >> (char)PlayerProp::LEVEL << player->getProp<PlayerProp::LEVEL>().serialize();
	dataPacket >> (char)PlayerProp::IPADDR << player->getProp<PlayerProp::IPADDR>().serialize();
	dataPacket >> (char)PlayerProp::ALIGNMENT << player->getProp<PlayerProp::ALIGNMENT>().serialize();
	dataPacket >> (char)PlayerProp::ADDITFLAGS << player->getProp<PlayerProp::ADDITFLAGS>().serialize();
	dataPacket >> (char)PlayerProp::PLAYERLISTSTATUS << player->getProp<PlayerProp::PLAYERLISTSTATUS>().serialize();
	sendPacket(dataPacket);
}

void ServerList::deletePlayer(const std::shared_ptr<Player>& player)
{
	assert(player != nullptr);
	sendPacket(CString() >> (char)SVO_PLYRREM >> (short)player->getId());
}

void ServerList::sendPlayers()
{
	// Clears the serverlist players
	sendPacket(CString() >> (char)SVO_SETPLYR);

	// Adds the players to the serverlist
	for (auto& player : m_server->getPlayerList() | std::views::values)
	{
		if (!player->isNC())
		{
			addPlayer(player);
			player->sendPacket(CString() >> (char)PLO_SERVERLISTCONNECTED);
		}
	}
}

void ServerList::sendPlayerPropertyUpdate(const PlayerID playerId, const PlayerProp propId, const std::string_view propVal)
{
	std::string_view propertyType;
	switch (propId)
	{
		case PlayerProp::NICKNAME: propertyType = "nickname"sv; break;
		case PlayerProp::HEADIMAGE: propertyType = "headimage"sv; break;
		case PlayerProp::PLAYERLISTSTATUS: propertyType = "playerliststatus"sv; break;
		case PlayerProp::ADDITFLAGS: propertyType = "additionalflags"sv; break;
		default: return;
	}

	sendTextLegacy("Listserver", "PlayerProp", string::to_string(playerId), string::toCSVFromPack(string::joinTwo(propertyType, propVal, "="sv)));
}

void ServerList::requestText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option)
{
	PlayerID player = 0;
	if (source.second == ScriptObjectType::PLAYER)
		player = static_cast<PlayerID>(source.first);

	sendPacket(CString() >> (char)SVO_REQUESTTEXTV2 >> (short)player << string::toCSVFromPack(caller, type, option));
	DEBUGPRINT("[HUB] OUT RequestTextV2 [{}]: {}", player, string::toCSVFromPack(caller, type, option));
}

void ServerList::sendText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	PlayerID player = 0;
	if (source.second == ScriptObjectType::PLAYER)
		player = static_cast<PlayerID>(source.first);

	sendPacket(CString() >> (char)SVO_SENDTEXTV2 >> (short)player << string::joinTwo(string::toCSVFromPack(caller, type, option), params));
	DEBUGPRINT("[HUB] OUT SendTextV2 [{}]: {}", player, string::joinTwo(string::toCSVFromPack(caller, type, option), params));
}

void ServerList::sendTextLegacy(const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	sendPacket(CString() >> (char)SVO_SENDTEXTV1 << string::joinTwo(string::toCSVFromPack(caller, type, option), params));
	DEBUGPRINT("[HUB] OUT SendTextV1: {}", string::joinTwo(string::toCSVFromPack(caller, type, option), params));
}

void ServerList::sendLoginPacketForPlayer(const std::shared_ptr<Player>& player, const CString& password, const CString& identity)
{
	sendPacket(CString() >> (char)SVO_VERIACC2 >> (char)player->account.name.length() << player->account.name >> (char)password.length() << password >> (short)player->getId() >> (char)player->getType() >> (short)identity.length() << identity);
}

void ServerList::sendServerHQ()
{
	if (m_server == nullptr)
		m_server = BabyDI::Get<Server>();

	const auto& adminsettings = m_server->getAdminSettings();
	sendPacket(CString() >> (char)SVO_SERVERHQPASS << adminsettings.get<std::string>("hq_password").value_or(""s));
	if (m_server->getSettings().get<bool>("onlystaff").value_or(false))
		sendPacket(CString() >> (char)SVO_SERVERHQLEVEL >> (char)0);
	else
		sendPacket(CString() >> (char)SVO_SERVERHQLEVEL >> (char)adminsettings.get<int>("hq_level").value_or(1));
}

/*
	Packet-Functions
*/
bool ServerList::parsePacket(CString& pPacket)
{
	while (pPacket.bytesLeft() > 0)
	{
		CString curPacket;
		if (m_nextIsRaw)
		{
			m_nextIsRaw = false;
			curPacket = pPacket.readChars(m_rawPacketSize);
		}
		else
			curPacket = pPacket.readString("\n");

		// read id & packet
		const unsigned char id = curPacket.readGUChar();

		// valid packet, call function
		(this->*TSLFunc[id])(curPacket);
	}

	return true;
}

void ServerList::msgSVI_NULL(CString& pPacket)
{
	pPacket.setRead(0);
	log::printLine(log::server, "Unknown Serverlist Packet: {} ({})\n", pPacket.readGUChar(), pPacket.text() + 1);
}

void ServerList::msgSVI_VERIACC(CString& pPacket)
{
	log::printLine(log::server, "** SVI_VERIACC is deprecated.  It should not be used.\n");
}

void ServerList::msgSVI_VERIGUILD(CString& pPacket)
{
	const unsigned short playerID = pPacket.readGUShort();
	const CString nickname = pPacket.readChars(pPacket.readGUChar());

	const auto p = m_server->getPlayer(playerID, PLTYPE_ANYPLAYER);
	if (p)
	{
		// Create the prop packet.
		const CString prop = CString() >> (char)PlayerProp::NICKNAME >> (char)nickname.length() << nickname;

		// Assign the nickname to the player.
		p->setNick(nickname, true);
		p->sendPacket(CString() >> (char)PLO_PLAYERPROPS << prop);

		// Tell everybody else the new nickname.
		m_server->sendPacketToAll(CString() >> (char)PLO_OTHERPLPROPS >> (short)playerID << prop, {p->getId()});
	}
}

void ServerList::msgSVI_FILESTART(CString& pPacket)
{
	log::printLine(log::server, "** SVI_FILESTART is deprecated.  It should not be used.");
}

void ServerList::msgSVI_FILEEND(CString& pPacket)
{
	log::printLine(log::server, "** SVI_FILEEND is deprecated.  It should not be used.");
}

void ServerList::msgSVI_FILEDATA(CString& pPacket)
{
	log::printLine(log::server, "** SVI_FILEDATA is deprecated.  It should not be used.");
}

void ServerList::msgSVI_VERSIONOLD(CString& pPacket)
{
	log::printLine(log::server, "You are running an old version of {} {}.", APP_VENDOR, APP_NAME);
	log::printLine(log::server, "An updated version is available online.");
}

void ServerList::msgSVI_VERSIONCURRENT(CString& pPacket)
{
	// Don't bother telling them they are running the latest version.
}

void ServerList::msgSVI_PROFILE(CString& pPacket)
{
	unsigned short requestPlayer = pPacket.readGUShort();
	CString targetPlayer = pPacket.readChars(pPacket.readGUChar());

	auto p1 = m_server->getPlayer(requestPlayer, PLTYPE_ANYPLAYER);
	if (p1 == nullptr)
		return;

	auto p2 = m_server->getPlayer(targetPlayer, PLTYPE_ANYPLAYER | PLTYPE_NPCSERVER);
	if (p2 == nullptr)
		return;

	// Scripted profiles.
	if (p1->usingScriptedProfile())
	{
		const auto& caller = p1->getProfileCaller();
		const auto name = pPacket.readChars(pPacket.readGUChar());
		const auto age = pPacket.readChars(pPacket.readGUChar());
		const auto sex = pPacket.readChars(pPacket.readGUChar());
		const auto country = pPacket.readChars(pPacket.readGUChar());
		const auto messenger = pPacket.readChars(pPacket.readGUChar());
		const auto email = pPacket.readChars(pPacket.readGUChar());
		const auto url = pPacket.readChars(pPacket.readGUChar());
		const auto hangout = pPacket.readChars(pPacket.readGUChar());
		const auto quote = pPacket.readChars(pPacket.readGUChar());
		const auto defaultVars = string::toCSVFromPack(
			std::string_view{caller},
			"lister"sv,
			"profile"sv,
			std::string_view{p2->account.name},
			name.toStringView(),
			age.toStringView(),
			sex.toStringView(),
			country.toStringView(),
			messenger.toStringView(),
			email.toStringView(),
			url.toStringView(),
			hangout.toStringView(),
			quote.toStringView()
		);

		// Online time, wrap in quotes.
		const auto time = p2->account.onlineSeconds;
		const auto onlineTime = std::format("\"{} hrs {} mins {} secs\"", time / 3600, (time / 60) % 60, time % 60);

		// Add all the specified variables to the profile string.
		// ReSharper disable once CppTooWideScopeInitStatement
		const auto customVars = string::toCSV(m_server->cached.playerProfileVariables.value.value() | std::views::transform([&p2](const std::string& str) { return collectProfileValue(p2, str, std::numeric_limits<size_t>::max()); }));
		if (customVars.empty())
			p1->sendPacket(CString() >> (char)PLO_SERVERTEXT << defaultVars << ',' << onlineTime);
		else p1->sendPacket(CString() >> (char)PLO_SERVERTEXT << defaultVars << ',' << onlineTime << ',' << customVars);
	}
	// Older, built-in profiles.
	else
	{
		// Start the profile string.
		CString profile;
		profile << p2->getProp<PlayerProp::ACCOUNTNAME>().serialize() << pPacket.readString("");

		// Add the time to the profile string.
		const auto time = p2->account.onlineSeconds;
		const auto onlineTime = std::format("{} hrs {} mins {} secs", time / 3600, (time / 60) % 60, time % 60);
		profile >> (char)onlineTime.length() << onlineTime;

		// Do the old profile method for the old clients.
		if (p1->isClient() && p1->getVersion() < CLVER_2_1)
		{
			CString val;

			val = CString(static_cast<int>(p2->account.kills));
			profile >> (char)val.length() << val;

			val = CString(static_cast<int>(p2->account.deaths));
			profile >> (char)val.length() << val;

			val = CString(p2->getProp<PlayerProp::FULLHEARTS>().value);
			profile >> (char)val.length() << val;

			auto rating = p2->getProp<PlayerProp::RATING>();
			val = CString(static_cast<int>(rating.rating)) << "/" << CString(static_cast<int>(rating.deviation));
			profile >> (char)val.length() << val;

			val = CString(p2->getProp<PlayerProp::ALIGNMENT>().value);
			profile >> (char)val.length() << val;

			val = CString(static_cast<int>(p2->getProp<PlayerProp::GRALATS2>().value));
			profile >> (char)val.length() << val;

			val = CString(p2->getProp<PlayerProp::SWORDIMAGE>().power.value_or(1));
			profile >> (char)val.length() << val;

			bool canSpin = ((p2->getProp<PlayerProp::STATUS>().value & PLSTATUS_HASSPIN) != 0 ? true : false);
			val = (canSpin) ? "true" : "false";
			profile >> (char)val.length() << val;
		}
		else if (!p2->isNPCServer())
		{
			// Add all the specified variables to the profile string.
			size_t count = 0;
			for (const auto& profileVariable : m_server->cached.playerProfileVariables.value.value())
			{
				// The Graal client has a buffer overflow with profile variables.
				// The first 8 can be safely used, everything else depends.
				// The 2.31 client was verified to work for 26 variables before hitting invalid memory.
				if (++count == 27)
					break;

				const auto strValue = collectProfileValue(p2, profileVariable, count);
				profile >> (char)strValue.length() << strValue;
			}
		}

		// Send the profiles.
		p1->sendPacket(CString() >> (char)PLO_PROFILE << profile);
	}
}

void ServerList::msgSVI_ERRMSG(CString& pPacket)
{
	log::printLine(log::server, "{} - [Error] {}", m_socket.getDescription(), pPacket.readString("").text());
}

void ServerList::msgSVI_VERIACC2(CString& pPacket)
{
	const CString account = pPacket.readChars(pPacket.readGUChar());
	const unsigned short id = pPacket.readGUShort();
	[[maybe_unused]] unsigned char type = pPacket.readGUChar();
	const CString message = pPacket.readString("");

	// Get the player.
	const auto player = m_server->getPlayer(id, PLTYPE_ANYPLAYER | PLTYPE_ANYNC);
	if (player == nullptr) return;

	// Overwrite the player's account name with the one from the listserver.
	if (account != "guest" || !player->getDeviceId().has_value())
		player->account.name = account.toString();

	// If we did not get the success message, inform the client of his failure.
	if (message != "SUCCESS")
	{
		player->account.loadOnly = true; // Prevent saving of the account.
		player->disconnect(message);
		return;
	}

	// Send the player his account.  If it fails, disconnect him.
	if (player->sendLogin() == false)
	{
		player->account.loadOnly = true; // Prevent saving of the account.
		player->disconnect();
	}
}

void ServerList::msgSVI_FILESTART2(CString& pPacket)
{
	log::printLine(log::server, "** SVI_FILESTART2 is deprecated.  It should not be used.\n");
}

void ServerList::msgSVI_FILEDATA2(CString& pPacket)
{
	log::printLine(log::server, "** SVI_FILEDATA2 is deprecated.  It should not be used.\n");
}

void ServerList::msgSVI_FILEEND2(CString& pPacket)
{
	log::printLine(log::server, "** SVI_FILEEND2 is deprecated.  It should not be used.\n");
}

void ServerList::msgSVI_PING(CString& pPacket)
{
	// When server pings, we pong
	sendPacket(CString() >> (char)SVO_PING);
}

void ServerList::msgSVI_RAWDATA(CString& pPacket)
{
	//m_nextIsRaw = true;
	//m_rawPacketSize = pPacket.readGInt();
}

void ServerList::msgSVI_FILESTART3(CString& pPacket)
{
	const unsigned char pTy = pPacket.readGUChar();
	std::filesystem::path filename{"world/global/"};
	const CString blank;
	switch (pTy)
	{
		case SVF_HEAD:
			filename /= "heads";
			break;
		case SVF_BODY:
			filename /= "bodies";
			break;
		case SVF_SWORD:
			filename /= "swords";
			break;
		case SVF_SHIELD:
			filename /= "shields";
			break;
		default:;
	}
	filename /= std::format("{}.partial", pPacket.readChars(pPacket.readGUChar()).toString());
	(void)blank.save(filename.string());
}

void ServerList::msgSVI_FILEDATA3(CString& pPacket)
{
	[[maybe_unused]] const unsigned char pTy = pPacket.readGUChar();
	auto category = fs::FileCategory::ALL;
	switch (pTy)
	{
		case SVF_HEAD:
			category = fs::FileCategory::HEAD;
			break;
		case SVF_BODY:
			category = fs::FileCategory::BODY;
			break;
		case SVF_SWORD:
			category = fs::FileCategory::SWORD;
			break;
		case SVF_SHIELD:
			category = fs::FileCategory::SHIELD;
			break;
		default:;
	}

	const auto filename = std::format("{}.partial", pPacket.readChars(pPacket.readGUChar()).toString());
	const auto fileData = m_server->getFileSystem().info(category, filename);
	if (fileData == nullptr) return;

	CString data;
	data.load(fileData->file.string());
	data << pPacket.readChars(pPacket.bytesLeft()); // Read the rest of the packet.
	(void)data.save(fileData->file.string());
}

void ServerList::msgSVI_FILEEND3(CString& pPacket)
{
	const unsigned short pid = pPacket.readGUShort();
	const unsigned char type = pPacket.readGUChar();
	const unsigned char doCompress = pPacket.readGUChar();
	const time_t modTime = pPacket.readGUInt5();
	const unsigned int fileLength = pPacket.readGUInt5();
	const CString shortName = pPacket.readString("");

	auto category = fs::FileCategory::ALL;
	switch (type)
	{
		case SVF_HEAD:
			category = fs::FileCategory::HEAD;
			break;
		case SVF_BODY:
			category = fs::FileCategory::BODY;
			break;
		case SVF_SWORD:
			category = fs::FileCategory::SWORD;
			break;
		case SVF_SHIELD:
			category = fs::FileCategory::SHIELD;
			break;
		default:;
	}

	const auto fileName = std::format("{}.partial", shortName.toString());
	const auto fileData = m_server->getFileSystem().info(category, fileName);
	if (fileData == nullptr)
		return;

	// Uncompress the file if compressed.
	if (doCompress == 1)
	{
		CString uncompress;
		uncompress.load(fileName);
		uncompress.zuncompressI(fileLength);
		(void)uncompress.save(fileName);
	}

	// Set the file mod time.
	fileData->setModTime(clock::from_time_t(modTime));

	// Rename the file.
	const auto newFileName = shortName.toString();
	std::filesystem::rename(fileData->file, fileData->file.parent_path() / newFileName);

	// Set the player props.
	if (const auto p = m_server->getPlayer(pid, PLTYPE_ANYPLAYER); p)
	{
		props::SetResults result;
		switch (type)
		{
			case SVF_HEAD:
				result = p->setPropWith<PlayerProp::HEADIMAGE>(props::SetBy::SERVER, shortName.toString());
				break;

			case SVF_BODY:
				result = p->setPropWith<PlayerProp::BODYIMAGE>(props::SetBy::SERVER, shortName.toString());
				break;

			case SVF_SWORD:
				result = p->setPropWith<PlayerProp::SWORDIMAGE>(props::SetBy::SERVER, shortName.toString());
				break;

			case SVF_SHIELD:
				result = p->setPropWith<PlayerProp::SHIELDIMAGE>(props::SetBy::SERVER, shortName.toString());
				break;

			default:;
		}

		// Send the prop.
		const uint8_t propId = result.resultPropIds.front();
		const CString prop = p->getProp(ENUM<PlayerProp>(propId))->serialize();
		if (result.resultFlags.test(props::SetResults::sendToAll))
			m_server->sendPacketToAll(CString() >> (char)PLO_OTHERPLPROPS >> (short)pid >> (char)propId << prop);
		if (const auto player = std::dynamic_pointer_cast<PlayerClient>(p); p && result.resultFlags.test(props::SetResults::sendToLevel))
			m_server->sendNonLevelBoundPacketToNearby(CString() >> (char)PLO_OTHERPLPROPS >> (short)pid >> (char)propId << prop, player->account.character.getGlobalPosition(), player->getLevel(), {pid});
		if (result.resultFlags.test(props::SetResults::sendToSource))
			p->sendPacket(CString() >> (char)PLO_PLAYERPROPS >> (char)propId << prop);
	}
}

void ServerList::msgSVI_SERVERINFO(CString& pPacket)
{
	const int pid = pPacket.readGUShort();
	const CString serverpacket = pPacket.readString("");

	// A hack to allow v5 clients to serverwarp to servers
	const auto player = m_server->getPlayer(pid, PLTYPE_ANYCLIENT);
	if (player && player->getVersion() >= CLVER_2_1)
		player->sendPacket(CString() >> (char)PLO_SERVERWARP << serverpacket);
}

void ServerList::msgSVI_REQUESTTEXT(CString& pPacket)
{
	// Deprecated
	DEBUGPRINT("[HUB] IN RequestTextV1: -> ReceiveText");
	return msgSVI_RECEIVETEXT(pPacket);
}

void ServerList::msgSVI_SENDTEXT(CString& pPacket)
{
	// Deprecated for standard sendtext, but still used for listserver commands.

	std::string_view messageView{pPacket.toStringView()};
	messageView.remove_prefix(1); // Remove the packet id.

	DEBUGPRINT("[HUB] IN SendTextV1: {}", messageView);

	// Get the caller, type, and option, leaving the params in the messageView.
	const auto caller = string::extractCSVToken(messageView);
	const auto type = string::extractCSVToken(messageView);
	const auto option = string::extractCSVToken(messageView);
	auto params = messageView;

	if (caller == "Listserver")
	{
		if (type == "SetRemoteIp")
		{
			m_serverRemoteIp = option;
			log::printLine(log::server, "listserver - Remote IP identified as '{}'.", m_serverRemoteIp);

			if (m_server->hasNPCServer())
				m_server->getNPCServer()->setRemoteIp(m_serverRemoteIp);
		}
		else if (type == "Modify" && option == "Server")
		{
			const auto serverName = string::extractCSVToken(params);

			while (!params.empty())
			{
				const auto keyValPair = string::extractCSVToken(params);
				const auto [key, val] = string::extractConfigParts(keyValPair, '=');

				if (key == "players")
				{
					if (int playerCount = 0; !string::toNumber<int>(val, playerCount) || playerCount < 0)
						m_serverListCount.erase(serverName);
					else
						m_serverListCount[serverName] = playerCount;
				}
			}
		}
		else if (type == "ExternalPlayer")
		{
			const auto serverName = string::extractCSVToken(params);

			if (option == "Add")
			{
				while (!params.empty())
				{
					const auto playerData = string::extractCSVToken(params);
					std::string_view playerView{playerData};

					const auto account = string::extractCSVToken(playerView);
					const auto nickname = string::extractCSVToken(playerView);
					const auto headImage = string::extractCSVToken(playerView);
					const auto additionalFlags = string::toNumber<uint8_t>(string::extractCSVToken(playerView));
					const auto playerListStatus = string::toNumber<uint8_t>(string::extractCSVToken(playerView));

					// Some versions of the server would send a relative file path instead of just a filename, so we need to extract the filename from the path.
					std::filesystem::path headPath{headImage};

					for (const auto& player : m_server->getPlayerList() | std::views::values)
					{
						if (player->isWatchingExternalServer(serverName))
							player->addExternalPlayer(serverName, account, nickname, headPath.filename().string(), additionalFlags, playerListStatus, PlayerListCategory::EXTERNAL);
					}
				}
			}
			else if (option == "Remove")
			{
				while (!params.empty())
				{
					const auto account = string::extractCSVToken(params);
					for (const auto& player : m_server->getPlayerList() | std::views::values)
					{
						if (player->isWatchingExternalServer(serverName))
							player->removeExternalPlayer(serverName, account);
					}
				}
			}
		}
	}
}

void ServerList::msgSVI_RECEIVETEXT(CString& pPacket)
{
	const PlayerID playerId = pPacket.readGUShort();
	const auto message = pPacket.readString("").toString();
	if (playerId == 0 || message.empty())
		return;

	DEBUGPRINT("[HUB] IN ReceiveText [{}]: {}", playerId, message);

	// Get the caller, type, and option, leaving the params in the messageView.
	const ScriptObject source = source::FromPlayer(playerId);
	std::string_view messageView{message};
	const auto caller = string::extractCSVToken(messageView);
	const auto type = string::extractCSVToken(messageView);
	const auto option = string::extractCSVToken(messageView);

	// Pass it to the service manager.
	m_server->getServiceManager().receiveText(source, caller, type, option, messageView);
}

void ServerList::msgSVI_PMPLAYER(CString& pPacket)
{
	const CString packet = pPacket.readString("");
	std::string_view data = packet.toStringView();

	const auto servername = string::extractCSVToken(data);
	const auto account = string::extractCSVToken(data);
	const auto nickname = string::extractCSVToken(data);
	const auto caller = string::extractCSVToken(data);	// GraalEngine
	const auto type = string::extractCSVToken(data);	// pmplayer
	const auto option = string::extractCSVToken(data);	// account
	std::string message{data};

	// Fix problems where the initial blank param is NOT quoted.
	// It should always be quoted.
	if (message.starts_with(','))
		message.insert(0, "\"\"");;

	if (const auto p = m_server->getPlayer(option, PLTYPE_ANYPLAYER | PLTYPE_NPCSERVER); p != nullptr)
	{
		p->addExternalServer(servername);
		p->addExternalPlayer(servername, account, nickname, std::nullopt, std::nullopt, std::nullopt, PlayerListCategory::EXTERNAL);
		if (const auto tmpPlyr = p->getExternalServerPlayer(servername, account); tmpPlyr != nullptr)
			p->sendPrivateMessage(tmpPlyr->getId(), message);
	}
}

void ServerList::msgSVI_ASSIGNPCID(CString& pPacket)
{
	const uint16_t id = pPacket.readGUShort();
	const uint8_t type = pPacket.readGUChar();
	const CString pcId = pPacket.readChars(pPacket.readGUChar());

	// Get the player, this should be a player who has not been loaded with the playerid of `id`
	const auto player = m_server->getPlayer(id, type);
	if (!player || player->isLoaded())
		return;

	player->setDeviceId(std::stoll(pcId.text()));
	player->account.name = std::format("pc:{}", pcId.toStringView());
}

void ServerList::msgSVI_REGISTERV4REPLY(CString& pPacket)
{
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal
