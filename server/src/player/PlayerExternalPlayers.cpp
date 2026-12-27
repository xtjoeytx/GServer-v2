#include <iterator>
#include <memory>
#include <vector>

#include <CString.h>
#include <IEnums.h>

#include <Server.h>
#include <object/NPC.h>
#include <object/Player.h>
#include <player/PlayerProps.h>
#include <utilities/CommonTypes.h>
#include <utilities/StringUtils.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

void Player::setExternalPlayerCategory(const PlayerListCategory val)
{
	m_externalPlayerCategory = ENUM(val);
	if (val != PlayerListCategory::PLAYERLIST)
		m_externalPlayerCategory |= ENUM(PlayerListCategory::EXTERNAL);
}

void Player::addExternalServer(const std::string_view server)
{
	if (std::ranges::contains(m_externalServerList, server))
		return;

	m_externalServerList.emplace_back(server);
}

void Player::removeExternalServer(const std::string_view server)
{
	if (!std::ranges::contains(m_externalServerList, server))
		return;

	// Iterate through the map, finding players in the server and removing them.
	// ReSharper disable once CppTooWideScopeInitStatement
	const auto ids = m_externalPlayers | std::views::transform([](const auto& pair) { return pair.first; }) | std::ranges::to<std::vector<PlayerID>>();
	for (const auto id : ids)
		removeExternalPlayer(id);

	// Find the player and remove him.
	std::erase(m_externalServerList, server);
}

void Player::setExternalServerPlayers(const std::string_view serverName, const std::string_view csvPlayerList)
{
	if (csvPlayerList.empty())
		return;

	auto players = string::fromCSV(csvPlayerList);
	std::unordered_set<PlayerID> removedPlayers;

	// Update existing players and mark ones that need to be removed.
	for (const auto& [externalId, externalPlayer] : m_externalPlayers)
	{
		if (externalPlayer == nullptr || externalPlayer->getServerName() != serverName)
			continue;

		// Check if the player is in the list.
		bool found = false;
		for (auto iter = players.begin(); iter != players.end(); ++iter)
		{
			std::string_view playerPair{*iter};
			if (const auto accountName = string::extractCSVToken(playerPair); string::equalsi(externalPlayer->account.name, accountName))
			{
				// Update the player.
				const auto nickName = string::extractCSVToken(playerPair);
				const auto headImage = string::extractCSVToken(playerPair);
				const auto additionalFlags = string::toNumber<uint8_t>(string::extractCSVToken(playerPair));
				const auto playerListStatus = string::toNumber<uint8_t>(string::extractCSVToken(playerPair));
				updateExternalPlayer(externalPlayer, serverName, accountName, nickName, headImage, additionalFlags, playerListStatus);

				// Remove them from the list of players to add, since they already exist.
				players.erase(iter);
				found = true;
				break;
			}
		}
		if (found) continue;

		// The player is not known.
		removedPlayers.emplace(externalId);
	}

	// Remove players.
	for (const auto& externalId : removedPlayers)
		removeExternalPlayer(externalId);

	// Add new players.
	for (std::string_view playerData : players)
	{
		const auto accountName = string::extractCSVToken(playerData);
		const auto nickName = string::extractCSVToken(playerData);
		const auto headImage = string::extractCSVToken(playerData);
		const auto additionalFlags = string::toNumber<uint8_t>(string::extractCSVToken(playerData));
		const auto playerListStatus = string::toNumber<uint8_t>(string::extractCSVToken(playerData));
		addExternalPlayer(serverName, accountName, nickName, headImage, additionalFlags, playerListStatus, PlayerListCategory::EXTERNAL);
	}
}

void Player::sendPrivateMessageToExternalPlayer(const std::string_view serverName, const std::string_view externalAccount, const std::string_view message) const
{
	const auto output = string::toCSVFromPack(
		serverName,
		std::string_view{account.name},
		std::string_view{account.character.nickName},
		"GraalEngine"sv,
		"pmplayer"sv,
		externalAccount
	);

	auto& list = m_server->getServerList();
	list.sendPacket(CString() >> (char)SVO_PMPLAYER >> (short)m_id << output << "," << message);
}

// ---------------------------

PlayerPtr Player::getExternalPlayer(const PlayerID id, const bool includeRC) const
{
	const auto iter = m_externalPlayers.find(id);
	if (iter == std::end(m_externalPlayers)) return nullptr;

	auto& externalPlayer = iter->second;
	if (!includeRC && externalPlayer->isControlClient()) return nullptr;
	return externalPlayer;
}

std::shared_ptr<Player> Player::addExternalPlayer(const std::string_view serverName, const std::string_view accountName, const std::string_view nickName, const std::optional<std::string_view>& headImage, const std::optional<uint8_t>& additionalFlags, const std::optional<uint8_t>& playerListStatus, const PlayerListCategory category)
{
	PlayerPtr externalPlayer = nullptr;
	if (category == PlayerListCategory::EXTERNAL)
		externalPlayer = getExternalServerPlayer(serverName, accountName);
	else externalPlayer = getExternalChatPlayer(serverName, accountName);

	if (externalPlayer != nullptr)
	{
		updateExternalPlayer(externalPlayer, serverName, accountName, nickName, headImage, additionalFlags, playerListStatus);
	}
	else
	{
		auto newId = m_externalPlayerIdGenerator.getAvailableId();
		externalPlayer = std::make_shared<Player>(nullptr, newId);
		externalPlayer->account.loadOnly = true;
		m_externalPlayers[newId] = externalPlayer;
		m_server->getAccountLoader().loadAccount(accountName, externalPlayer->account);
		externalPlayer->setId(newId);
		externalPlayer->setServerName(serverName);
		externalPlayer->setExternalPlayerCategory(category);
		externalPlayer->setNick(std::format("{} (on {})", nickName, serverName));
		externalPlayer->account.name = accountName;
		externalPlayer->account.communityName = accountName;
		if (headImage.has_value())
			externalPlayer->account.character.headImage = headImage.value();
		if (additionalFlags.has_value())
			externalPlayer->setPropWith<PlayerProp::ADDITFLAGS>(props::SetBy::SERVER, additionalFlags.value());
		if (playerListStatus.has_value())
			externalPlayer->setPropWith<PlayerProp::PLAYERLISTSTATUS>(props::SetBy::SERVER, playerListStatus.value());

		// Send the props out.
		if (isRC())
		{
			sendPacket(CString() >> (char)PLO_ADDPLAYER >> (short)externalPlayer->getId() << externalPlayer->getProp<PlayerProp::ACCOUNTNAME>().serialize()
				>> (char)PlayerProp::NICKNAME << externalPlayer->getProp<PlayerProp::NICKNAME>().serialize()
				>> (char)PlayerProp::HEADIMAGE << externalPlayer->getProp<PlayerProp::HEADIMAGE>().serialize()
				>> (char)PlayerProp::ADDITFLAGS << externalPlayer->getProp<PlayerProp::ADDITFLAGS>().serialize()
				>> (char)PlayerProp::PLAYERLISTSTATUS << externalPlayer->getProp<PlayerProp::PLAYERLISTSTATUS>().serialize()
				>> (char)PlayerProp::PLAYERLISTCATEGORY << externalPlayer->getProp<PlayerProp::PLAYERLISTCATEGORY>().serialize()
				>> (char)PlayerProp::COMMUNITYNAME << externalPlayer->getProp<PlayerProp::COMMUNITYNAME>().serialize());
		}
		else
		{
			sendPacket(CString() >> (char)PLO_OTHERPLPROPS >> (short)externalPlayer->getId()
				>> (char)PlayerProp::ACCOUNTNAME << externalPlayer->getProp<PlayerProp::ACCOUNTNAME>().serialize()
				>> (char)PlayerProp::NICKNAME << externalPlayer->getProp<PlayerProp::NICKNAME>().serialize()
				>> (char)PlayerProp::HEADIMAGE << externalPlayer->getProp<PlayerProp::HEADIMAGE>().serialize()
				>> (char)PlayerProp::ADDITFLAGS << externalPlayer->getProp<PlayerProp::ADDITFLAGS>().serialize()
				>> (char)PlayerProp::PLAYERLISTSTATUS << externalPlayer->getProp<PlayerProp::PLAYERLISTSTATUS>().serialize()
				>> (char)PlayerProp::PLAYERLISTCATEGORY << externalPlayer->getProp<PlayerProp::PLAYERLISTCATEGORY>().serialize()
				>> (char)PlayerProp::COMMUNITYNAME << externalPlayer->getProp<PlayerProp::COMMUNITYNAME>().serialize());
		}
	}

	return externalPlayer;
}

void Player::updateExternalPlayer(PlayerPtr externalPlayer, const std::string_view serverName, const std::string_view accountName, const std::string_view nickName, const std::optional<std::string_view>& headImage, const std::optional<uint8_t>& additionalFlags, const std::optional<uint8_t>& playerListStatus)
{
	// Check if the player is already known.
	if (externalPlayer == nullptr)
	{
		const auto iter = std::ranges::find_if(m_externalPlayers, [&serverName, &accountName](decltype(m_externalPlayers)::const_reference kvp)
		{
			return kvp.second->getServerName() == serverName && string::equalsi(kvp.second->account.name, accountName);
		});
		if (iter != m_externalPlayers.end())
			externalPlayer = iter->second;
	}

	if (externalPlayer == nullptr)
	{
		addExternalPlayer(serverName, accountName, nickName, headImage, additionalFlags, playerListStatus, PlayerListCategory::EXTERNAL);
	}
	else
	{
		CString packet = CString() >> (char)PLO_OTHERPLPROPS >> (short)externalPlayer->getId();

		// Set props.
		externalPlayer->setNick(CString() << nickName << " (on " << serverName << ")");
		packet >> (char)PlayerProp::NICKNAME << externalPlayer->getProp<PlayerProp::NICKNAME>().serialize();
		if (headImage.has_value())
		{
			externalPlayer->setPropWith<PlayerProp::HEADIMAGE>(SetBy::SERVER, std::string{headImage.value()});
			packet >> (char)PlayerProp::HEADIMAGE << externalPlayer->getProp<PlayerProp::HEADIMAGE>().serialize();
		}
		if (additionalFlags.has_value())
		{
			externalPlayer->setPropWith<PlayerProp::ADDITFLAGS>(props::SetBy::SERVER, additionalFlags.value());
			packet >> (char)PlayerProp::ADDITFLAGS << externalPlayer->getProp<PlayerProp::ADDITFLAGS>().serialize();
		}
		if (playerListStatus.has_value())
		{
			externalPlayer->setPropWith<PlayerProp::PLAYERLISTSTATUS>(props::SetBy::SERVER, playerListStatus.value());
			packet >> (char)PlayerProp::PLAYERLISTSTATUS << externalPlayer->getProp<PlayerProp::PLAYERLISTSTATUS>().serialize();
		}

		// Send the props out.
		sendPacket(packet);
	}
}

void Player::removeExternalPlayer(PlayerID id)
{
	if (isRC())
		sendPacket(CString() >> (char)PLO_DELPLAYER >> id);
	else
		sendPacket(CString() >> (char)PLO_OTHERPLPROPS >> id >> (char)PlayerProp::DISCONNECT);

	m_externalPlayerIdGenerator.freeId(id);
	m_externalPlayers.erase(id);
}

void Player::removeExternalPlayer(const std::string_view serverName, const std::string_view accountName)
{
	for (const auto& [externalId, externalPlayer] : m_externalPlayers)
	{
		if (externalPlayer == nullptr || externalPlayer->getServerName() != serverName || !string::equalsi(externalPlayer->account.name, accountName))
			continue;

		removeExternalPlayer(externalId);
		return;
	}
}

// ---------------------------

PlayerPtr Player::getExternalServerPlayer(const std::string_view serverName, const std::string_view externalAccountName, const bool includeRC) const
{
	for (const auto& externalPlayer : m_externalPlayers | std::views::values)
	{
		if (externalPlayer == nullptr || (!includeRC && externalPlayer->isControlClient()))
			continue;
		if (externalPlayer->getServerName() != serverName)
			continue;
		if (externalPlayer->getExternalPlayerCategory() != ENUM(PlayerListCategory::EXTERNAL))
			continue;

		// Compare account names and category.
		if (string::equalsi(externalPlayer->account.name, externalAccountName))
			return externalPlayer;
	}
	return nullptr;
}

// ---------------------------

PlayerPtr Player::getExternalChatPlayer(const std::string_view serverName, const std::string_view externalAccountName) const
{
	for (const auto& externalPlayer : m_externalPlayers | std::views::values)
	{
		if (externalPlayer == nullptr)
			continue;
		if (externalPlayer->getServerName() != serverName)
			continue;
		if (externalPlayer->getExternalPlayerCategory() == ENUM(PlayerListCategory::EXTERNAL))
			continue;

		// Compare account names.
		if (string::equalsi(externalPlayer->account.name, externalAccountName))
			return externalPlayer;
	}
	return nullptr;
}

void Player::addChatChannel(const std::string_view channel)
{
	const auto channelAccount = std::format("irc:{}", channel);

	// ReSharper disable once CppTooWideScopeInitStatement
	const auto iter = std::ranges::find_if(m_externalPlayers, [&channelAccount](decltype(m_externalPlayers)::const_reference kvp) { return string::equalsi(kvp.second->account.name, channelAccount); });
	if (iter != m_externalPlayers.end())
	{
		const auto& [externalId, channelPlayer] = *iter;
		channelPlayer->setExternalPlayerCategory(PlayerListCategory::CHANNELOPEN);
		sendPacket(CString() >> (char)PLO_OTHERPLPROPS >> (short)externalId >> (char)PlayerProp::PLAYERLISTCATEGORY << channelPlayer->getProp<PlayerProp::PLAYERLISTCATEGORY>().serialize());
	}
}

void Player::removeChatChannel(const std::string_view channel)
{
	const auto channelAccount = std::format("irc:{}", channel);
	for (auto iter = m_externalPlayers.begin(); iter != m_externalPlayers.end();)
	{
		const auto& [externalId, externalPlayer] = *iter;
		if (externalPlayer == nullptr || externalPlayer->getServerName() != channel)
		{
			++iter;
			continue;
		}

		// Erase users in the channel.
		if (externalPlayer->getExternalPlayerCategory() & ENUM(PlayerListCategory::CHANNELUSER))
		{
			if (isRC())
				sendPacket(CString() >> (char)PLO_DELPLAYER >> externalId);
			else
				sendPacket(CString() >> (char)PLO_OTHERPLPROPS >> externalId >> (char)PlayerProp::DISCONNECT);

			m_externalPlayerIdGenerator.freeId(externalId);
			iter = m_externalPlayers.erase(iter);
			continue;
		}

		// Close the channel player.
		externalPlayer->setExternalPlayerCategory(PlayerListCategory::CHANNELCLOSED);
		sendPacket(CString() >> (char)PLO_OTHERPLPROPS >> externalId >> (char)PlayerProp::PLAYERLISTCATEGORY << externalPlayer->getProp<PlayerProp::PLAYERLISTCATEGORY>().serialize());
		++iter;
	}
}

void Player::addChatChannelUser(const std::string_view channel, const std::string_view accountName, const std::string_view nickName)
{
	addExternalPlayer(channel, accountName, nickName, std::nullopt, std::nullopt, std::nullopt, PlayerListCategory::CHANNELUSER);
}

void Player::removeChatChannelUser(const std::string_view channel, const std::string_view accountName)
{
	for (const auto& externalPlayer : m_externalPlayers | std::views::values)
	{
		if (externalPlayer == nullptr || externalPlayer->getServerName() != channel)
			continue;
		if (!string::equalsi(externalPlayer->account.name, accountName))
			continue;

		if (isRC())
			sendPacket(CString() >> (char)PLO_DELPLAYER >> externalPlayer->getId());
		else
			sendPacket(CString() >> (char)PLO_OTHERPLPROPS >> externalPlayer->getId() >> (char)PlayerProp::DISCONNECT);

		m_externalPlayerIdGenerator.freeId(externalPlayer->getId());
		m_externalPlayers.erase(externalPlayer->getId());
		break;
	}
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal
