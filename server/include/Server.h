#ifndef SERVER_H
#define SERVER_H

#include <array>
#include <chrono>
#include <climits>
#include <concepts>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <iterator>
#include <memory>
#include <optional>
#include <ranges>
#include <set>
#include <string_view>
#include <string>
#include <thread>
#include <unordered_map>
#include <utility>
#include <vector>

#include <CSocket.h>

#include <CString.h>
#include <IEnums.h>

#include <Account.h>
#include <ServerList.h>
#include <UpdatePackage.h>
#include <animation/GameAni.h>
#include <filesystem/FileSystem.h>
#include <level/Level.h>
#include <level/LevelItem.h>
#include <level/LevelShoot.h>
#include <level/LevelTileTypes.h>
#include <level/Map.h>
#include <loader/IAccountLoader.h>
#include <loader/INPCLoader.h>
#include <misc/UPNP.h>
#include <misc/WordFilter.h>
#include <object/NPC.h>
#include <object/Player.h>
#include <scripting/ScriptContainers.h>
#include <scripting/ScriptTypes.h>
#include <utilities/CommandDispatcher.h>
#include <utilities/CommonTypes.h>
#include <utilities/Extents.h>
#include <utilities/Settings.h>
#include <utilities/StringUtils.h>
#include <utilities/generator/IdGenerator.h>
#include <utilities/generator/TimeoutGenerator.h>
#include <utilities/manager/ResourceManager.h>
#include <utilities/manager/ServiceManager.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

class PlayerClient;
class ScriptClass;
class Map;
class Weapon;
class NPCServer;

enum // Socket Type
{
	SOCK_PLAYER = 0,
	SOCK_SERVER = 1,
};

enum
{
	FS_ALL = 0,
	FS_FILE = 1,
	FS_LEVEL = 2,
	FS_HEAD = 3,
	FS_BODY = 4,
	FS_SWORD = 5,
	FS_SHIELD = 6,
};
constexpr int FS_COUNT = 7;

enum class ServerGeneration
{
	// 1.x
	CLASSIC = 0,

	// 2.x/3.x
	NEWMAIN,

	// 4.x and up
	MODERN
};

enum class ServerMode
{
	// The normal.
	NORMAL = 0,

	// Kingdoms mode, disables lots of built-in features.
	KINGDOMS,

	// Kingdoms mode, with additional body colors.
	NEWWORLD
};

inline constexpr std::array<std::string_view, 3> ServerGenerationNames{
	"classic",
	"newmain",
	"modern",
};

/// @brief Cached settings directly queried from the server by other classes.
struct ExternalServerCachedSettings
{
	SettingCache<uint32_t> maxPlayers{"maxplayers", 128};
	SettingCache<bool> sleepWhenNoPlayers{"sleepwhennoplayers", true};
	SettingCache<bool> localhostMode{"localhost", false};
	SettingCache<std::string> unstickMeLevel{"unstickmelevel", "onlinestartlocal.nw"};
	std::array<SettingCache<float>, 2> unstickMeTile{{{"unstickmex", 30.0f}, {"unstickmey", 30.5f}}};
	SettingCache<int> unstickMeSeconds{"unstickmetime", 30};
	SettingCache<bool> enableBushItemDrops{"bushitems", true};
	SettingCache<bool> enableVaseItemDrops{"vasesdrop", true};
	SettingCache<bool> disableItemDropping{"disableitemdropping", false};
	SettingCache<bool> enableInsideSyncDistance{"syncbydistanceinside", false};
	std::array<SettingCache<uint32_t>, 2> syncDistance{{{"syncdistancex", 192}, {"syncdistancey", 192}}};
	SettingCache<bool> sendToNearbyBigmapLevels{"sendtonearbybigmaplevels", true};
	SettingCache<uint32_t> eventDistance{"eventdistance", 64};
	SettingCache<uint32_t> triggerDistance{"triggerdistance", 10};
	SettingCache<bool> sendTriggerActionsToPlayers{"sendplayertriggers", true};
	SettingCache<bool> disableExplosions{"noexplosions", false};
	SettingCache<bool> enableClientsidePushPull{"clientsidepushpull", true};
	SettingCache<uint16_t> tileRespawnTime{"respawntime", 15};
	SettingCache<bool> enableIdleDisconnect{"disconnectifnotmoved", true};
	SettingCache<int> idleTimeoutSeconds{"maxnomovement", 1200};
	SettingCache<bool> enablePermanentTileChanges{"savelevels", false};
	SettingCache<bool> saveTileChangesToLevelFile{"levelsautosave", false};
	SettingCache<bool> dontAddServerFlags{"dontaddserverflags", false};
	SettingCache<uint32_t> unloadInactiveLevelTime{"unloadinactiveleveltime", 600};
	SettingCache<bool> saveNPCsOnLevelCache{"savenpcsonlevelcache", true};
	// flag/triggerhacks
	SettingCache<bool> enableFlaghackMovement{"flaghack_movement", true};
	SettingCache<bool> enableTriggerhackExecscript{"triggerhack_execscript", false};
	SettingCache<bool> enableTriggerhackFiles{"triggerhack_files", false};
	SettingCache<bool> enableTriggerhackGroups{"triggerhack_groups", true};
	SettingCache<bool> enableTriggerhackGuilds{"triggerhack_guilds", false};
	SettingCache<bool> enableTriggerhackLevels{"triggerhack_levels", false};
	SettingCache<bool> enableTriggerhackProps{"triggerhack_props", false};
	SettingCache<bool> enableTriggerhackRC{"triggerhack_rc", false};
	SettingCache<bool> enableTriggerhackWeapons{"triggerhack_weapons", false};
	// npc-server
	SettingCache<bool> serverside{"serverside", false};
	SettingCache<bool> forceClientsideLinks{"clientsidelinks", false};
	SettingCache<bool> forceClientsideSigns{"clientsidesigns", false};
	SettingCache<bool> enableItemDropEvents{"itemdropevents", false};
	SettingCache<bool> itemDropEventsOnlyForGralats{"itemdropeventsonlyforgralats", false};
	SettingCache<bool> projectilesStopOnWall{"projectilesstoponwall", true};
	SettingCache<bool> runAllScriptEvents{"runallscriptevents", false};
	SettingCache<std::vector<std::string>> npcCarryObjectImages{"npccarryobjectimages", {"bushitem.png","signitem.png","vaseitem.png","stoneitem.png","blackstoneitem.png","bombitem.png","hotbombitem.png","superbombitem.png","joltbombitem.png","hotjoltbombitem.png","noneitem.png"}};
	// security
	SettingCache<bool> normalAdminsCanChangeGralats{"normaladminscanchangegralats", true};
	SettingCache<std::vector<std::string>> protectedWeapons{"protectedweapons", {}};
	SettingCache<std::vector<std::string>> jailLevels{"jaillevels", {"police2.graal", "police4.graal"}};
	// player
	SettingCache<bool> enableDefaultWeapons{"defaultweapons", true};
	SettingCache<uint8_t> maxHeartLimit{"heartlimit", 3};
	SettingCache<int8_t> swordPowerLimit{"swordlimit", 3};
	SettingCache<uint8_t> shieldPowerLimit{"shieldlimit", 3};
	SettingCache<bool> enableHealingSwords{"healswords", false};
	SettingCache<bool> enableExBodyColors{"enableexbodycolors", false};
	SettingCache<bool> playerTouchesMeNoZ{"playertouchsmenoz", false};
	SettingCache<bool> lockPlayerZ{"lockplayerz", false};
	SettingCache<bool> enableAPSystem{"apsystem", true};
	std::array<SettingCache<uint16_t>, 6> apSystemThresholdSeconds{{{"aptime0", 30}, {"aptime1", 90}, {"aptime2", 300}, {"aptime3", 600}, {"aptime4", 1200}, {"aptime5", 1200}}};
	SettingCache<std::vector<std::string>> playerProfileVariables{"profilevars", {"Kills:=playerkills", "Deaths:=playerdeaths", "Maxpower:=playerfullhearts", "Rating:=playerrating", "Alignment:=playerap", "Gralat:=playerrupees", "Swordpower:=playerswordpower", "Spin Attack:=canspin"}};
	SettingCache<std::vector<std::string>> playerStatusList{"playerlisticons", {"Online", "Away", "DND", "Eating", "Hiding", "No PMs", "RPing", "Sparring", "PKing"}};
	SettingCache<std::vector<std::string>> playerSwordGanis{"playerswordganis", {"sword"}};
	// account
	SettingCache<bool> saveGuestAccounts{"saveguestaccounts", false};
	SettingCache<bool> allowGuestAccountConversion{"allowguestaccountconversion", true};
	// diagnostics
	SettingCache<bool> warnOnMissingFiles{"warnonmissingfiles", false};
	SettingCache<bool> warnOnLargeFiles{"warnonlargefiles", false};
	SettingCache<bool> warnOnFilesystemIssues{"warnonfilesystemissues", true};
	SettingCache<bool> warnOnInvalidLevelSections{"warnoninvalidlevelsections", false};
	SettingCache<bool> logCorruptPackets{"logcorruptpackets", false};

	void bind(Server* server);
};

using AnimationManager = ResourceManager<GameAni, Server*>;
using PackageManager = ResourceManager<UpdatePackage, Server*>;
using TriggerDispatcher = CommandDispatcher<std::string, Player*, std::vector<std::string>&>;

class Server : public CSocketStub
{
	friend class NPCServer;
	friend class FlatFileNPCLoader;

public:
	// Required by CSocketStub.
	bool onRecv() override;
	bool onSend() override { return true; }
	bool onRegister() override { return true; }
	void onUnregister() override {}
	SOCKET getSocketHandle() override { return m_playerSock.getHandle(); }
	bool canRecv() override { return true; }
	bool canSend() override { return false; }

	explicit Server(CString pName);
	~Server() override;
	void operator()();
	void cleanup();
	void restart();
	bool running = false;

	int init(std::string_view serverip, std::string_view serverport, std::string_view localip, std::string_view serverinterface);
	bool doMain();

	void initVariables();
	void initTimedEvents();
	void initFilesystemCallbacks();

	// Server Configuration
	static void performMigrations();
	int loadConfigFiles();
	void prepareSettings();
	void loadSettings();
	void loadAdminSettings();
	void loadAllowedVersions();
	void loadServerFileSystem();
	void loadWorldFileSystem();
	void loadServerMessage();
	void loadIPBans();
	void loadTranslations() const;
	void loadWordFilter();
	void loadServerFlags();
	static void loadGuilds();
	void loadMaps(bool print = false);
	int loadServerObjects();
	void loadWeapons(bool print = false);
	void loadMapLevels() const;
	void loadGanis();

	// Folder Configuration
	void loadAllFolders();
	void loadFolderConfig();

	// NPC-Server
	void loadNPCServer();

public:
	// Save Functions
	void saveServerFlags();
	void saveWeapons();

public:
	const auto& getAllowedVersionString() const { return m_allowedVersionString; }
	const auto& getAllowedVersions() const { return m_allowedVersions; }
	const auto& getFrameStartTime() const { return m_frameStartTime; }
	const auto& getFrameStartTimeHighPrecision() const { return m_frameStartTimeHighPrecision; }
	const auto& getMapList() const { return m_mapList; }
	const auto& getNWTime() const { return m_serverTime; }
	const auto& getName() const { return m_name; }
	const auto& getServerMessage() const { return m_serverMessage; }
	const auto& getServerStartTime() const { return m_serverStartTime; }

public:
	auto& getAccountLoader() const { return *m_accountLoader; }
	auto& getAdminSettings() { return m_adminSettings; }
	auto& getAnimationManager() { return m_animationManager; }
	auto& getFileSystem() { return m_fsWorld; }
	auto& getFileSystemServer() { return m_fsServer; }
	auto& getGmapLevelList() { return m_gmapLevels; }
	auto& getLevelList() { return m_levelList; }
	auto& getNPCIdGenerator() { return m_npcIdGenerator; }
	auto& getNPCList() { return m_npcList; }
	auto& getNPCLoader() const { return *m_npcLoader; }
	auto& getPackageManager() { return m_packageManager; }
	auto& getPlayerIdGenerator() { return m_playerIdGenerator; }
	auto& getPlayerList() { return m_playerList; }
	auto& getServerList() { return m_serverlist; }
	auto& getServiceManager() { return m_serviceManager; }
	auto& getSettings() { return m_settings; }
	auto& getSocketManager() { return m_sockManager; }
	auto& getTriggerDispatcher() { return m_triggerActionDispatcher; }
	auto& getWeaponList() { return m_weaponList; }
	auto& getWordFilter() { return m_wordFilter; }

public:
	/// @brief Gets a stubbed level with the given name (a stubbed level is not yet loaded).
	/// @param levelName The name of the level.
	/// @param groupName The name of the group the level belongs to (if any).
	/// @return A shared pointer to a Level.
	std::shared_ptr<Level> getStubbedLevel(std::string_view levelName, std::string_view groupName = ""sv);

	/// @brief Gets a fully loaded level with the given name using no hinting.
	/// @param levelName The name of the level.
	/// @return A shared pointer to a Level.
	std::shared_ptr<Level> getLoadedLevelNoHint(std::string_view levelName);

	/// @brief Gets a fully loaded level with the given name, using a player as a hint.
	/// @param levelName The name of the level.
	/// @param player The player to get the level for (since the level might be instanced for that player).
	/// @return A shared pointer to a Level.
	std::shared_ptr<Level> getLoadedLevel(std::string_view levelName, const std::shared_ptr<Player>& player);

	/// @brief Gets a fully loaded level with the given name, using the a level as a hint.
	/// @param levelName The name of the level.
	/// @param hintLevel The level to use as a hint (since it might be a group map).
	/// @return A shared pointer to a Level.
	std::shared_ptr<Level> getLoadedLevel(std::string_view levelName, std::shared_ptr<Level> hintLevel);

	/// @brief Gets the cached static data for the given level (tiles, links, signs, npcs, etc), loading it if it hasn't been loaded yet.
	/// @param levelName The name of the level.
	/// @return A shared pointer to a LevelStaticData.
	std::shared_ptr<StaticLevelData> getCachedLevelData(std::string_view levelName);

	/// @brief Restores archived board modifications for the given level.
	/// @param levelName The name of the level for which to restore modifications.
	/// @param subLevel The sub-level for which to restore modifications.
	void restoreArchivedBoardModifications(std::string_view levelName, const std::shared_ptr<SubLevel>& subLevel);

	/// @brief Finds a loaded map.
	/// @param mapName The name of the map.
	/// @return A shared pointer to a Map.
	std::shared_ptr<Map> findMap(std::string_view mapName) const noexcept;

	/// @brief Finds the map that contains the given level.
	/// @param levelName The name of the level.
	/// @return A shared pointer to a Map.
	std::shared_ptr<Map> findMapForLevel(std::string_view levelName) const noexcept;

	/// @brief Finds the map that contains the given level.
	/// @param mapType Restricts the search to maps of the given type.
	/// @param levelName The name of the level.
	/// @return A shared pointer to a Map.
	std::shared_ptr<Map> findMapForLevel(MapType mapType, std::string_view levelName) const noexcept;

	/// @brief Finds the appropriate gmap that contains the given level, given the level's name and taking into account singleplayer or group maps.
	/// @param levelName The name of the level.
	/// @param player The player to use as a hint for which gmap to return (since the level might be instanced for that player).
	/// @return A shared pointer to a Level.
	std::shared_ptr<Level> findGmapForLevel(std::string_view levelName, const std::shared_ptr<Player>& player) noexcept;

	/// @brief Gets the tileset type for the given level.
	/// @param level The level.
	/// @return A TilesetType enum value.
	tileset::TilesetType getTilesetTypeForLevel(const std::shared_ptr<Level>& level) const noexcept;
	tileset::TilesetType getTilesetTypeForLevel(const std::shared_ptr<const Level>& level) const noexcept;

	/// @brief Gets the tile type at the given index for the given tileset.
	/// @param tileset The tileset type.
	/// @param tile The tile index.
	/// @return The TileType enum value.
	static tileset::TileType getTileTypeForTile(tileset::TilesetType tileset, uint16_t tile) noexcept;

public:
	LevelItemType rollBushItemDrop() const;
	[[a::inline]] const auto& getAllowedDeathDrops() const noexcept;

public:
	std::shared_ptr<NPC> getNPC(NPCID id) const;
	std::shared_ptr<NPC> addNPC(std::string_view image, std::string_view script, float x, float y, const std::weak_ptr<Level>& level, NPCStorageType storageType, bool sendToPlayers = false, std::string_view type = {});
	std::shared_ptr<NPC> addNPC(NPCPtr npc, bool sendToPlayers = false);
	bool deleteNPC(NPCID id, bool eraseFromLevel = true);
	bool deleteNPC(const std::shared_ptr<NPC>& npc, bool eraseFromLevel = true);

public:
	template<class T = Player> std::shared_ptr<T> getPlayer(PlayerID id) const;
	template<class T = Player> std::shared_ptr<T> getPlayer(PlayerID id, int type) const;
	template<class T = Player> std::shared_ptr<T> getPlayer(const CString& account, int type) const;

	bool addPlayer(const PlayerPtr& player, PlayerID id = USHRT_MAX);
	bool deletePlayer(const PlayerPtr& player);
	bool swapPlayer(const PlayerPtr& old_player, const PlayerPtr& new_player);
	void recordPlayerLoggedIn(const PlayerPtr& player);
	bool warpPlayerToSafePlace(PlayerID playerId) const;

public:
	std::optional<std::string> getFlag(std::string_view flagName) const;
	bool deleteFlag(std::string_view flagName, bool sendToPlayers = true);
	bool setFlag(std::string_view flagPair, bool sendToPlayers = true);
	bool setFlag(std::string_view flagName, std::optional<std::string> flagValue, bool sendToPlayers = true);

public:
	void calculateNWTime();
	bool isIpBanned(const CString& ip) const;
	bool isStaff(const CString& accountName) const;
	[[a::inline]] bool isKingdomsMode() const noexcept;
	[[a::inline]] bool isNewWorldMode() const noexcept;

public:
	void hitObjectsAtPoint(const TilePosition& pos, int8_t power, const std::weak_ptr<Level>& level, const PlayerPtr& source) const;
	void hitObjectsAtPoint(const TilePosition& pos, int8_t power, const std::weak_ptr<Level>& level, const NPCPtr& source) const;
	void hitPlayer(PlayerID playerId, int8_t power, float fromX, float fromY, const std::shared_ptr<NPC>& source) const;

public:
	std::string getLogDateTimeString() const;
	void logToFile(const std::filesystem::path& fileName, std::string_view message, bool writeTimestamp = true) const;
	[[a::inline]] void logToFile(std::filesystem::path fileName, string::InputRangeNotString auto&& messages) const;
	void logToFileSafely(const std::filesystem::path& fileName, std::string_view message, bool writeTimestamp = true) const;
	[[a::inline]] void logToFileSafely(std::filesystem::path fileName, string::InputRangeNotString auto&& messages) const;
	static void logPacketDump(std::string_view from, const CString& packet);

public:
	bool processRCChat(std::string_view message, const std::weak_ptr<Player>& sender = {});

public:
	void sendToRC(const CString& pMessage, const std::weak_ptr<Player>& pSender = {});
	void sendToNC(const CString& pMessage, const std::weak_ptr<Player>& pSender = {});
	void sendTriggerAction(PlayerID toPlayerId, NPCID fromNpcId, const LocalPixelPosition& localPosition, std::string_view action, std::string_view params) const;
	void sendTriggerAction(const LevelPtr& toLevel, NPCID fromNpcId, const PixelPosition& position, std::string_view action, std::string_view params) const;

public:
	using PlayerPredicate = std::function<bool(const Player*)>;
	void sendPacketToAll(const CString& packet, const std::set<PlayerID>& exclude = {}, const PlayerPredicate& sendIf = nullptr) const;
	void sendPacketToType(int who, const CString& pPacket, const std::weak_ptr<Player>& pPlayer = {}) const;
	void sendPacketToType(int who, const CString& pPacket, const Player* pPlayer) const;
	void sendPacketToOneLevelPart(const CString& packet, const PixelPosition& position, const LevelPtr& level, const std::set<PlayerID>& exclude = {}, const PlayerPredicate& sendIf = nullptr) const;
	void sendPacketToOneLevelPart(const CString& packet, const LevelPtr& level, const MapPosition& mapPosition, const std::set<PlayerID>& exclude = {}, const PlayerPredicate& sendIf = nullptr) const;
	void sendNonLevelBoundPacketToNearby(const CString& packet, const PixelPosition& position, const LevelPtr& level, const std::set<PlayerID>& exclude = {}, const PlayerPredicate& sendIf = nullptr) const;
	void sendPacketToNearby(const CString& packet, const PixelPosition& position, const LevelPtr& level, const std::set<PlayerID>& exclude = {}, const PlayerPredicate& sendIf = nullptr) const;
	void sendPacketToLevelAndPastVisitorsAfter(const StaticLevelData* level, clock::time_point modTime, const CString& packet) const;

public:
	void sendShootToOneLevel(const LevelShoot* shoot, const std::shared_ptr<Level>& level) const;

public:
	// Weapon Management
	std::shared_ptr<Weapon> getWeapon(std::string_view name);
	bool NC_AddWeapon(const std::shared_ptr<Weapon>& pWeaponObj);
	bool NC_DelWeapon(std::string_view pWeaponName);
	void updateWeaponForPlayers(const Weapon* weapon);
	void updateWeaponForPlayers(const std::shared_ptr<Weapon>& weapon);
	void updateClassForPlayers(const std::shared_ptr<ScriptClass>& scriptClass);

public:
	bool hasNPCServer() const { return m_playerList.contains(NPCServerPlayerID); }
	std::shared_ptr<NPCServer> getNPCServer() const { return m_npcServer; }

	void queueNPCEventLocal(const LevelPtr& level, ScriptEventType type, ScriptObject source, auto&&... args)
	{
		if (!hasNPCServer()) return;
		if (level == nullptr) return;
		for (auto& npcid : level->getNPCs())
		{
			if (auto npc = getNPC(npcid); npc)
				npc->scripting.events.addEvent(type, source, std::forward<decltype(args)>(args)...);
		}
	}

	void queueNPCEvent(const LevelPtr& level, const PixelPosition& position, ScriptEventType type, ScriptObject source, auto&&... args)
	{
		if (!hasNPCServer()) return;
		if (level == nullptr) return;
		const auto eventDistance = cached.eventDistance.getValue() * Level::pixelsPerTile().width();
		for (const auto npcid : level->findNPCsInRangeByDistance(position, eventDistance))
		{
			if (const auto npc = getNPC(npcid); npc)
				npc->scripting.events.addEvent(type, source, std::forward<decltype(args)>(args)...);
		}
	}

public:
	[[a::inline]] const std::string& getShootParams() const;
	[[a::inline]] void setShootParams(std::string&& params);

	void setShootParams(std::ranges::forward_range auto&& params)
		requires std::same_as<std::ranges::range_value_t<decltype(params)>, std::string>
	{
		m_shootParams = string::toCSVFromPack(params);
	}

public:
	/// @brief Schedules a task to be executed after a specified delay.
	/// @param delay The time duration to wait before executing the task.
	/// @param task The function to execute after the delay.
	void scheduleTask(precise_clock::duration delay, std::function<void()> task);

public:
	ServerGeneration Generation{ServerGeneration::NEWMAIN};
	ScriptContainer Scripting;

	std::array<double, 7> groundHeights = {0.0, 3.0, 4.0, 5.0, 25.0, 55.0, 65.0};

public:
	// Publicly visible settings.
	ExternalServerCachedSettings cached;

private:
	bool doTimedEvents(int iterations);

	bool m_doRestart = false;

	fs::FileSystem m_fsWorld, m_fsServer;
	CSocket m_playerSock;
	CSocketManager m_sockManager;
	WordFilter m_wordFilter;
	AnimationManager m_animationManager;
	PackageManager m_packageManager;
	ServiceManager m_serviceManager;
	CString m_allowedVersionString, m_name, m_serverMessage;
	std::string m_overrideIp, m_overrideLocalIp, m_overridePort, m_overrideInterface;
	std::vector<CString> m_allowedVersions, m_foldersConfig, m_ipBans;
	std::vector<std::pair<LevelItemType, int>> m_bushDrops;
	std::vector<LevelItemType> m_deathDrops;
	ServerMode m_serverMode = ServerMode::NORMAL;

	Settings m_adminSettings;
	Settings m_settings;

	SettingCache<std::string> m_generationString{"generation", "classic"};
	SettingCache<bool> m_classicStyleLogs{"classicstylelogs", false};
	SettingCache<bool> m_newTilesets{"newtilesets", false};
	SettingCache<std::vector<std::string>> m_newTilesetLevels{"newtilesetlevels", {}};
	SettingCache<std::vector<std::string>> m_staffList{"staff"};
	SettingCache<std::vector<std::string>> m_bushItemTypes{"bushitemtypes", {"greenrupee", "bluerupee", "heart", "bombs"}};
	SettingCache<std::vector<std::string>> m_deathItemTypes{"deathitemtypes", {"greenrupee", "bluerupee", "redrupee", "goldrupee", "bombs", "darts"}};
	SettingCache<std::vector<std::string>> m_gmaps{"gmaps", {}};
	SettingCache<std::vector<std::string>> m_bigmaps{"maps", {}};
	SettingCache<std::vector<std::string>> m_groupmaps{"groupmaps", {}};
	SettingCache<std::vector<std::string>> m_singleplayerLevels{"singleplayerlevels", {}};

	std::unique_ptr<IAccountLoader> m_accountLoader;
	std::unique_ptr<INPCLoader> m_npcLoader;

	std::vector<std::shared_ptr<Map>> m_mapList;
	string_map<std::shared_ptr<StaticLevelData>> m_cachedLevelDataList;
	string_map<std::shared_ptr<Level>> m_levelList;
	string_multimap<std::weak_ptr<Level>> m_gmapLevels;
	string_map<std::vector<LevelBoardChange>> m_archivedBoardChanges;

	string_map<std::shared_ptr<Weapon>> m_weaponList;
	std::unordered_map<NPCID, std::shared_ptr<NPC>> m_npcList;
	IdGenerator<NPCID> m_npcIdGenerator{NPCID_GEN_DATABASE_LOCALN};

	std::unordered_map<PlayerID, std::shared_ptr<Player>> m_playerList;
	IdGenerator<PlayerID> m_playerIdGenerator{PLAYERID_GEN};

	TimeoutGenerator m_timedEvents1s{1s, true};
	TimeoutGenerator m_timedNWTime5s{5s, true};
	TimeoutGenerator m_timedSave1m{1min, true};
	TimeoutGenerator m_timedMaintenance5m{5min, true};
	std::vector<std::pair<precise_clock::duration, std::function<void()>>> m_scheduledTasks;
	clock::time_point m_serverStartTime;
	clock::time_point m_frameStartTime;
	precise_clock::time_point m_frameStartTimeHighPrecision;
	uint32_t m_serverTime;

	// Trigger dispatcher
	TriggerDispatcher m_triggerActionDispatcher;
	void createTriggerCommands(TriggerDispatcher::Builder builder);

	std::string m_shootParams;

	std::shared_ptr<NPCServer> m_npcServer;
	ServerList m_serverlist;

	std::unique_ptr<UPNP> m_upnp;
	std::thread m_upnpThread;
};

inline const auto& Server::getAllowedDeathDrops() const noexcept
{
	return m_deathDrops;
}

inline std::shared_ptr<NPC> Server::getNPC(const NPCID id) const
{
	if (const auto iter = m_npcList.find(id); iter != std::end(m_npcList))
		return iter->second;

	return nullptr;
}

inline bool Server::isKingdomsMode() const noexcept
{
	return m_serverMode == ServerMode::KINGDOMS;
}

inline bool Server::isNewWorldMode() const noexcept
{
	return m_serverMode == ServerMode::NEWWORLD;
}

inline void Server::logToFile(std::filesystem::path fileName, string::InputRangeNotString auto&& messages) const
{
	bool first = true;
	for (const auto& message : messages)
	{
		logToFile(fileName, message, first);
		first = false;
	}
}

inline void Server::logToFileSafely(std::filesystem::path fileName, string::InputRangeNotString auto&& messages) const
{
	bool first = true;
	for (const auto& message : messages)
	{
		logToFileSafely(fileName, message, first);
		first = false;
	}
}

inline void Server::sendToRC(const CString& pMessage, const std::weak_ptr<Player>& pSender)
{
	std::string_view message = pMessage.toStringView();
	message = string::peekLine(message);

	if (!processRCChat(message, pSender))
		sendPacketToType(PLTYPE_ANYRC, CString() >> (char)PLO_RC_CHAT << message, pSender);
}

inline void Server::sendToNC(const CString& pMessage, const std::weak_ptr<Player>& pSender)
{
	std::string_view message = pMessage.toStringView();
	message = string::peekLine(message);

	if (!processRCChat(message, pSender))
		sendPacketToType(PLTYPE_ANYNC, CString() >> (char)PLO_RC_CHAT << message, pSender);
}

template<class T>
inline std::shared_ptr<T> Server::getPlayer(const PlayerID id) const
{
	const auto iter = m_playerList.find(id);
	if (iter == std::end(m_playerList))
		return nullptr;

	if constexpr (std::same_as<T, Player>)
		return iter->second;

	return std::dynamic_pointer_cast<T>(iter->second);
}

template<class T>
inline std::shared_ptr<T> Server::getPlayer(const PlayerID id, int type) const
{
	auto player = getPlayer<T>(id);
	if (player == nullptr || !(player->getType() & type))
		return nullptr;

	return player;
}

template<class T>
inline std::shared_ptr<T> Server::getPlayer(const CString& account, int type) const
{
	for (const auto& player : m_playerList | std::views::values)
	{
		// Check if its the type of player we are looking for
		if (!player || !(player->getType() & type))
			continue;

		// Compare account names.
		if (string::equalsi(player->account.name, account.toStringView()))
		{
			if constexpr (std::same_as<T, Player>)
				return player;

			return std::dynamic_pointer_cast<T>(player);
		}
	}

	return nullptr;
}

inline const std::string& Server::getShootParams() const
{
	return m_shootParams;
}

inline void Server::setShootParams(std::string&& params)
{
	m_shootParams = std::move(params);
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal

#endif // SERVER_H
