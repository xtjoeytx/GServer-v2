#ifndef NPCSERVER_H
#define NPCSERVER_H

#include <chrono>
#include <concepts>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <string_view>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include <level/Level.h>
#include <level/LevelTileTypes.h>
#include <npcserver/PlayerNPCServer.h>
#include <object/NPC.h>
#include <scripting/IScriptEngine.h>
#include <scripting/ScriptClass.h>
#include <scripting/ScriptContainers.h>
#include <scripting/ScriptSystem.h>
#include <scripting/ScriptTypes.h>
#include <utilities/CommonTypes.h>
#include <utilities/Extents.h>
#include <utilities/StringUtils.h>
#include <utilities/generator/TimeoutGenerator.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

class Server;
class NPC;
class Player;

class NPCServer
{
public:
	NPCServer();
	NPCServer(const NPCServer&) = delete;
	NPCServer(NPCServer&&) = delete;
	NPCServer& operator=(const NPCServer&) = delete;
	NPCServer& operator=(NPCServer&&) = delete;

public:
	void initialize();
	void setRemoteIp(std::string_view host);
	void sendNCLoginToPlayer(const std::shared_ptr<Player>& player);

public:
	void update(TimeoutGenerator::time_point currentTime = precise_clock::now());

public:
	template<class T = Player> std::shared_ptr<T> getPlayer(PlayerID id) const;
	template<class T = Player> std::shared_ptr<T> getPlayer(PlayerID id, int type) const;
	template<class T = Player> std::shared_ptr<T> getPlayer(const std::string& account, int type) const;
	[[a::inline]] std::shared_ptr<PlayerNPCServer> getPlayerNPCServer() const;

public:
	[[a::inline]] const auto& getGlobalNPCList() const noexcept;
	[[a::inline]] const auto& getClassList() const noexcept;
	[[a::inline]] auto& getPlayerList() noexcept;

public:
	[[a::inline]] void addEventToControlNPC(ScriptEventType type, const ScriptObject& source, string::NotInputRangeNotString auto&&... args);
	[[a::inline]] void addEventToControlNPC(ScriptEventType type, const ScriptObject& source, string::InputRangeNotString auto&& range);
	[[a::inline]] size_t addEventToLevelNPCsAtPosition(ScriptEventType type, const ScriptObject& source, const std::weak_ptr<Level>& level, const PixelPosition& pos, auto&& arg1, auto&&... args);
	[[a::inline]] size_t addEventToLevelNPCsAtPosition(ScriptEventType type, const ScriptObject& source, const std::weak_ptr<Level>& level, const PixelPosition& pos, std::ranges::forward_range auto&& range);

public:
	void playerLogin(const std::shared_ptr<Player>& player);
	void playerLogout(const std::shared_ptr<Player>& player);

public:
	std::shared_ptr<NPC> getNPC(NPCID id) const;

	/// @brief Finds an NPC by name.
	/// @details Only database NPCs can be found by name.  Level NPCs are excluded.
	/// @param name The name of the NPC
	/// @return A shared pointer to the NPC.
	std::shared_ptr<NPC> getNPCByName(const std::string& name);

	std::shared_ptr<NPC> addNPC(std::string_view image, std::string_view script, const std::shared_ptr<Level>& level, const TilePosition& location, std::string_view type = NPCTYPE_LOCAL);
	std::shared_ptr<NPC> addNPC(std::string_view name, NPCID id, std::string_view type, std::string_view scripter, const std::shared_ptr<Level>& level, const TilePosition& location);
	std::shared_ptr<NPC> addNPCFromFile(const std::filesystem::path& filePath);
	void deleteNPC(NPCID id);
	void unloadNPC(NPCID id);
	void saveNPCs();
	void saveNPC(NPCID id);
	//std::vector<std::pair<double, std::string>> calculateNPCStats();

public:
	bool hasClass(std::string_view name) const;
	std::shared_ptr<ScriptClass> getClass(std::string_view name) const;
	std::shared_ptr<ScriptClass> addClass(std::string_view className, std::string_view classCode);
	std::shared_ptr<ScriptClass> loadClass(const std::filesystem::path& filePath);
	bool deleteClass(std::string_view className);
	void updateClass(std::string_view className, std::string_view classCode);

public:
	void showImage(const std::shared_ptr<NPC>& npc, uint8_t index, const PixelPosition& position, std::string_view image) const;
	void showText(const std::shared_ptr<NPC>& npc, uint8_t index, const PixelPosition& position, std::string_view text, std::string_view font = {}, std::string_view style = {}) const;
	void showGani(const std::shared_ptr<NPC>& npc, uint8_t index, const PixelPosition& position, std::string_view animation, uint8_t direction) const;
	void showPoly(const std::shared_ptr<NPC>& npc, uint8_t index, uint8_t dimensions, const std::vector<double>& points) const;
	void changeShowImgColors(const std::shared_ptr<NPC>& npc, uint8_t index, float red, float green, float blue, float alpha) const;
	void changeShowImgMode(const std::shared_ptr<NPC>& npc, uint8_t index, uint8_t drawMode) const;
	void changeShowImgPart(const std::shared_ptr<NPC>& npc, uint8_t index, const ImagePartRectangle& imagePart) const;
	void changeShowImgLayer(const std::shared_ptr<NPC>& npc, uint8_t index, uint8_t layer) const;
	void changeShowImgZoom(const std::shared_ptr<NPC>& npc, uint8_t index, float zoom) const;
	void hideImages(const std::shared_ptr<NPC>& npc, uint8_t index, std::optional<uint8_t> endIndex = std::nullopt) const;

public:
	tileset::TileType getTileType(uint16_t tile, const std::shared_ptr<Level>& level) const noexcept;

public:
	ScriptSystem scripting;
	std::weak_ptr<IScriptEngine> gs1;
	std::weak_ptr<IScriptEngine> gs2;

private:
	void run(TimeoutGenerator::time_delta delta);
	void processControlNPCs() const;
	void processDeletedNPCs();
	void processUnloadedNPCs();
	void processDeletedPlayers();

private:
	void loadClasses();
	void loadDatabaseNPCs();

private:
	Server* m_server;

	std::shared_ptr<PlayerNPCServer> m_npcServerPlayer;
	std::string m_ncHost;
	uint16_t m_ncPort = 14900;

	clock::time_point m_frameStartTime;

	TimeoutGenerator m_runTimeout{100ms, true};
	TimeoutGenerator m_timedSave{5min, true};

	bool m_sleeping = false;
	bool m_firstNPCSave = true;

	std::unordered_map<NPCID, std::weak_ptr<NPC>> m_globalNPCList;
	std::unordered_set<NPCID> m_deletedNPCs;
	std::unordered_set<NPCID> m_unloadedNPCs;
	std::unordered_map<PlayerID, std::shared_ptr<Player>> m_playerList;
	std::unordered_set<std::shared_ptr<Player>> m_deletedPlayers;
	string_map<std::shared_ptr<ScriptClass>> m_classList;
};

template<class T>
inline std::shared_ptr<T> NPCServer::getPlayer(const PlayerID id) const
{
	// The NPC-Server player is not stored in the player list, so we need to check for it separately.
	if (id == NPCServerPlayerID)
	{
		if constexpr (std::same_as<T, PlayerNPCServer>)
			return m_npcServerPlayer;
		return std::dynamic_pointer_cast<T>(m_npcServerPlayer);
	}

	// Check for external players known by the NPC-server.
	if (id >= PLAYERID_GEN_EXTERNAL)
	{
		if (const auto player = m_npcServerPlayer->getExternalPlayer(id, true); player != nullptr)
			return std::dynamic_pointer_cast<T>(player);
	}

	const auto iter = m_playerList.find(id);
	if (iter == std::end(m_playerList))
		return nullptr;

	if constexpr (std::same_as<T, Player>)
		return iter->second;

	return std::dynamic_pointer_cast<T>(iter->second);
}

template<class T>
inline std::shared_ptr<T> NPCServer::getPlayer(const PlayerID id, int type) const
{
	auto player = getPlayer<T>(id);
	if (player == nullptr || !(player->getType() & type))
		return nullptr;

	return player;
}

template<class T>
inline std::shared_ptr<T> NPCServer::getPlayer(const std::string& account, const int type) const
{
	for (const auto& player : m_playerList | std::views::values)
	{
		// Check if its the type of player we are looking for
		if (!player || !(player->getType() & type))
			continue;

		// Compare account names.
		if (string::equalsi(player->account.name, account))
		{
			if constexpr (std::same_as<T, Player>)
				return player;

			return std::dynamic_pointer_cast<T>(player);
		}
	}

	return nullptr;
}

inline std::shared_ptr<PlayerNPCServer> NPCServer::getPlayerNPCServer() const
{
	return m_npcServerPlayer;
}

inline const auto& NPCServer::getGlobalNPCList() const noexcept
{
	return m_globalNPCList;
}

inline const auto& NPCServer::getClassList() const noexcept
{
	return m_classList;
}

inline auto& NPCServer::getPlayerList() noexcept
{
	return m_playerList;
}

inline void NPCServer::addEventToControlNPC(const ScriptEventType type, const ScriptObject& source, string::NotInputRangeNotString auto&&... args)
{
	for (auto& npcPtr : m_globalNPCList | std::views::values)
	{
		if (auto npc = npcPtr.lock(); npc != nullptr && npc->scriptType == NPCTYPE_CONTROL)
			npc->scripting.events.addEvent(type, source, args...);
	}
}

inline void NPCServer::addEventToControlNPC(const ScriptEventType type, const ScriptObject& source, string::InputRangeNotString auto&& range)
{
	for (auto& npcPtr : m_globalNPCList | std::views::values)
	{
		if (auto npc = npcPtr.lock(); npc != nullptr && npc->scriptType == NPCTYPE_CONTROL)
			npc->scripting.events.addEvent(type, source, std::forward<decltype(range)>(range));
	}
}

inline size_t NPCServer::addEventToLevelNPCsAtPosition(const ScriptEventType type, const ScriptObject& source, const std::weak_ptr<Level>& level, const PixelPosition& pos, auto&& arg1, auto&&... args)
{
	const auto levelPtr = level.lock();
	if (levelPtr == nullptr)
		return 0;

	auto eventDistance = m_server->cached.eventDistance.getValue();
	if (type == ScriptEventType::TRIGGERACTION)
		eventDistance = m_server->cached.triggerDistance.getValue();

	size_t count = 0;
	for (const auto& id : levelPtr->findNPCsInRangeByDistance(pos, eventDistance * Level::pixelsPerTile().width()))
	{
		if (auto npc = m_server->getNPC(id); npc != nullptr)
		{
			if (positionInRectangle(pos, npc->getEventBoundingBox()))
			{
				++count;
				npc->scripting.events.addEvent(type, source, arg1, args...);
			}
		}
	}
	return count;
}

inline size_t NPCServer::addEventToLevelNPCsAtPosition(const ScriptEventType type, const ScriptObject& source, const std::weak_ptr<Level>& level, const PixelPosition& pos, std::ranges::forward_range auto&& range)
{
	const auto levelPtr = level.lock();
	if (levelPtr == nullptr)
		return 0;

	auto eventDistance = m_server->cached.eventDistance.getValue();
	if (type == ScriptEventType::TRIGGERACTION)
		eventDistance = m_server->cached.triggerDistance.getValue();

	size_t count = 0;
	for (const auto& id : levelPtr->findNPCsInRangeByDistance(pos, eventDistance * Level::pixelsPerTile().width()))
	{
		if (auto npc = m_server->getNPC(id); npc != nullptr)
		{
			if (positionInRectangle(pos, npc->getEventBoundingBox()))
			{
				++count;
				npc->scripting.events.addEvent(type, source, std::forward<decltype(range)>(range));
			}
		}
	}
	return count;
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal

#endif // NPCSERVER_H
