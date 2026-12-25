#include <array>
#include <cstdint>
#include <optional>
#include <vector>

#include <CEncryption.h>
#include <CString.h>
#include <IConfig.h>
#include <IEnums.h>
#include <IUtil.h>

#include <Server.h>
#include <network/IPacketHandler.h>
#include <npcserver/NPCServer.h>
#include <object/NPC.h>
#include <object/Player.h>
#include <player/PlayerNC.h>
#include <utilities/Log.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

using PacketHandleFunc = HandlePacketResult(PlayerNC::*)(CString&);
using PacketHandleArray = std::array<PacketHandleFunc, 256>;

static PacketHandleArray GeneratePacketHandlers()
{
	PacketHandleArray handlers{};
	handlers.fill(nullptr);

	handlers[PLI_RC_CHAT] = &PlayerNC::msgPLI_RC_CHAT;
	handlers[PLI_NC_NPCGET] = &PlayerNC::msgPLI_NC_NPCGET;
	handlers[PLI_NC_NPCDELETE] = &PlayerNC::msgPLI_NC_NPCDELETE;
	handlers[PLI_NC_NPCRESET] = &PlayerNC::msgPLI_NC_NPCRESET;
	handlers[PLI_NC_NPCSCRIPTGET] = &PlayerNC::msgPLI_NC_NPCSCRIPTGET;
	handlers[PLI_NC_NPCWARP] = &PlayerNC::msgPLI_NC_NPCWARP;
	handlers[PLI_NC_NPCFLAGSGET] = &PlayerNC::msgPLI_NC_NPCFLAGSGET;
	handlers[PLI_NC_NPCSCRIPTSET] = &PlayerNC::msgPLI_NC_NPCSCRIPTSET;
	handlers[PLI_NC_NPCFLAGSSET] = &PlayerNC::msgPLI_NC_NPCFLAGSSET;
	handlers[PLI_NC_NPCADD] = &PlayerNC::msgPLI_NC_NPCADD;
	handlers[PLI_NC_CLASSEDIT] = &PlayerNC::msgPLI_NC_CLASSEDIT;
	handlers[PLI_NC_CLASSADD] = &PlayerNC::msgPLI_NC_CLASSADD;
	handlers[PLI_NC_LOCALNPCSGET] = &PlayerNC::msgPLI_NC_LOCALNPCSGET;
	handlers[PLI_NC_WEAPONLISTGET] = &PlayerNC::msgPLI_NC_WEAPONLISTGET;
	handlers[PLI_NC_WEAPONGET] = &PlayerNC::msgPLI_NC_WEAPONGET;
	handlers[PLI_NC_WEAPONADD] = &PlayerNC::msgPLI_NC_WEAPONADD;
	handlers[PLI_NC_WEAPONDELETE] = &PlayerNC::msgPLI_NC_WEAPONDELETE;
	handlers[PLI_NC_CLASSDELETE] = &PlayerNC::msgPLI_NC_CLASSDELETE;
	handlers[PLI_NC_LEVELLISTGET] = &PlayerNC::msgPLI_NC_LEVELLISTGET;

	return handlers;
}

///////////////////////////////////////////////////////////////////////////////

HandlePacketResult PlayerNC::handlePacket(const std::optional<uint8_t> id, CString& packet)
{
	static PacketHandleArray PacketHandlers = GeneratePacketHandlers();

	const auto handle = id.has_value() ? PacketHandlers[id.value()] : nullptr;
	if (handle == nullptr)
		return Player::handlePacket(id, packet);

	try
	{
		m_lastData = clock::now();

		const auto result = (this->*handle)(packet);
		if (result == HandlePacketResult::Bubble)
			return Player::handlePacket(id, packet);

		return result;
	}
	catch (const std::exception& e)
	{
		if (m_server->cached.logCorruptPackets.getValue() == true)
			Server::logPacketDump(std::format("NC '{}'", account.name), packet);

		disconnect(e.what());
		return HandlePacketResult::Failed;
	}
	catch (...)
	{
		if (m_server->cached.logCorruptPackets.getValue() == true)
			Server::logPacketDump(std::format("NC '{}'", account.name), packet);

		disconnect("Unknown exception while handling packet.");
		return HandlePacketResult::Failed;
	}

	return HandlePacketResult::Failed;
}

///////////////////////////////////////////////////////////////////////////////

bool PlayerNC::handleLogin(CString& pPacket)
{
	// Read Player-Ip
	account.ipAddress = m_playerSock->getRemoteIp();
#ifdef HAVE_INET_PTON
	inet_pton(AF_INET, account.ipAddress.c_str(), &m_accountIp);
#else
	m_accountIp = inet_addr(account.ipAddress.c_str());
#endif

	m_type = (1 << pPacket.readGChar());

	// Set the encryptions.
	switch (m_type)
	{
		default:
		case PLTYPE_NC:
			Encryption.setGeneration(EncryptionGeneration::GEN_2);
			break;
	}

	// Newer RC clients have an encryption key.
	if (Encryption.getGeneration() > EncryptionGeneration::GEN_3)
	{
		m_encryptionKey = static_cast<unsigned char>(pPacket.readGChar());

		Encryption.reset(m_encryptionKey);
		if (Encryption.getGeneration() > EncryptionGeneration::GEN_3)
			m_fileQueue.setCodec(Encryption.getGeneration(), m_encryptionKey);
	}

	// Read Client-Version
	m_version = pPacket.readChars(8);
	m_versionId = getVersionIDByVersion(m_version);

	// Read Account & Password
	account.name = pPacket.readChars(pPacket.readGUChar()).toString();
	account.communityName = account.name;
	const CString password = pPacket.readChars(pPacket.readGUChar());

	// Client Identity: win,"",02e2465a2bf38f8a115f6208e9938ac8,ff144a9abb9eaff4b606f0336d6d8bc5,"6.2 9200 "
	//					{platform}, {mobile provides 'dc:id2'}, {md5hash:harddisk-id}, {md5hash:network-id}, {uname(release, version)}, {android-id}
	const CString identity = pPacket.readString("");

	// Print the login.
	log::print(log::server, "New login: {} ", account.name);
	switch (m_type)
	{
		default:
		case PLTYPE_NC:
			log::print(log::server, "[NC]");
			break;
	}
	log::printLine(log::server, " [{} ({})]", m_version, getVersionString(m_version, m_type));

	// Identity parsing.
	if (!identity.isEmpty())
	{
		auto indent = log::server.indent();
		DEBUGPRINT("Identity:  {}", identity);
		const auto identityTokens = identity.tokenize(",", true);
		account.platform = identityTokens[0];
	}

	// Check for available slots on the server.
	if (m_server->getPlayerList().size() >= m_server->cached.maxPlayers.getValue())
	{
		log::printLine(log::rc, "** [Disconnect] '{}': Server is full.", account.name);
		sendPacket(CString() >> (char)PLO_DISCMESSAGE << "This server has reached its player limit.");
		return false;
	}

	// Verify login details with the serverlist.
	// TODO: localhost mode.
	if (!m_server->getServerList().getConnected())
	{
		sendPacket(CString() >> (char)PLO_DISCMESSAGE << "The login server is offline.  Try again later.");
		return false;
	}

	m_server->getServerList().sendLoginPacketForPlayer(shared_from_this(), password, identity);
	return true;
}

bool PlayerNC::sendLogin()
{
	if (Player::sendLogin() == false)
		return false;

	if (const auto npcServer = m_server->getNPCServer(); npcServer != nullptr)
	{
		// Send database npcs
		for (const auto& npcList = npcServer->getGlobalNPCList(); const auto& npcPtr : npcList | std::views::values)
		{
			auto npc = npcPtr.lock();
			if (npc == nullptr) continue;

			const CString npcPacket = CString() >> (char)PLO_NC_NPCADD >> (int)npc->id
				>> (char)NPCProp::NAME << npc->getProp<NPCProp::NAME>().serialize()
				>> (char)NPCProp::TYPE << npc->getProp<NPCProp::TYPE>().serialize()
				>> (char)NPCProp::LEVEL << npc->getProp<NPCProp::LEVEL>().serialize();
			sendPacket(npcPacket);
		}

		// Send classes
		CString classPacket;
		for (const auto& classList = npcServer->getClassList(); const auto& key : classList | std::views::keys)
		{
			classPacket.clear();
			classPacket >> (char)PLO_NC_CLASSADD << key;
			sendPacket(classPacket);
		}
	}

	// Send list of currently connected NC's
	for (const auto& playerList = m_server->getPlayerList(); auto& player : playerList | std::views::values)
	{
		if (player.get() != this && player->isNC())
			sendPacket(CString() >> (char)PLO_RC_CHAT << "New NC: " << player->account.name);
	}

	// Announce to other nc's that we logged in
	m_server->sendPacketToType(PLTYPE_ANYNC, CString() >> (char)PLO_RC_CHAT << "New NC: " << account.name, this);

	return true;
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal
