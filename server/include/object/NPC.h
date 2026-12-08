#ifndef NPC_H
#define NPC_H

#include <array>
#include <bitset>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <deque>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string_view>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include <CString.h>

#include <object/Character.h>
#include <object/ShowImg.h>
#include <scripting/Script.h>
#include <scripting/ScriptContainers.h>
#include <scripting/ScriptTypes.h>
#include <utilities/CommonTypes.h>
#include <utilities/Events.h>
#include <utilities/Extents.h>
#include <utilities/PropertySerializers.h>
#include <utilities/std/generator.h>

using namespace preagonal::props;

////////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
////////////////////////////////////////////////////////////////////////////////

inline constexpr std::array<uint8_t, 30> NPCGaniAttrPackets = {36, 37, 38, 39, 40, 44, 45, 46, 47, 53, 54, 55, 56, 57, 58, 59, 60, 61, 62, 63, 64, 65, 66, 67, 68, 69, 70, 71, 72, 73};

class FlatFileNPCLoader;
class Level;
class Player;
class ScriptClass;
class Server;

using PlayerPtr = std::shared_ptr<Player>;

enum class NPCProp : uint8_t
{
	IMAGE = 0,
	SCRIPT = 1,
	X = 2,
	Y = 3,
	HALFHEARTS = 4,
	GRALATS = 5,
	ARROWS = 6,
	BOMBS = 7,
	GLOVEPOWER = 8,
	BOMBPOWER = 9,
	SWORDIMAGE = 10,
	SHIELDIMAGE = 11,
	GANI = 12, // NPCPROP_BOWGIF in pre-2.x
	VISFLAGS = 13,
	BLOCKFLAGS = 14,
	MESSAGE = 15,
	HURTDXDY = 16,
	ID = 17,
	SPRITE = 18,
	COLORS = 19,
	NICKNAME = 20,
	HORSEIMAGE = 21,
	HEADIMAGE = 22,
	SAVE0 = 23,
	SAVE1 = 24,
	SAVE2 = 25,
	SAVE3 = 26,
	SAVE4 = 27,
	SAVE5 = 28,
	SAVE6 = 29,
	SAVE7 = 30,
	SAVE8 = 31,
	SAVE9 = 32,
	// 1.3+
	ALIGNMENT = 33,
	IMAGEPART = 34,
	// 1.4+
	BODYIMAGE = 35,
	// 2.02+
	GATTRIB1 = 36,
	GATTRIB2 = 37,
	GATTRIB3 = 38,
	GATTRIB4 = 39,
	GATTRIB5 = 40,
	// 2.121+ (possibly)
	GMAPLEVELX = 41,
	GMAPLEVELY = 42,
	Z = 43,
	// 2.13+
	GATTRIB6 = 44,
	GATTRIB7 = 45,
	GATTRIB8 = 46,
	GATTRIB9 = 47,

	// --- NOT HANDLED BY CLIENT, DO NOT SEND
	UNKNOWN48 = 48,
	SCRIPTER = 49, // My guess is UNKNOWN48 or this is the scripter's name
	NAME = 50,
	TYPE = 51,
	LEVEL = 52,
	// --- END NOT HANDLED BY CLIENT

	// 2.19+
	GATTRIB10 = 53,
	GATTRIB11 = 54,
	GATTRIB12 = 55,
	GATTRIB13 = 56,
	GATTRIB14 = 57,
	GATTRIB15 = 58,
	GATTRIB16 = 59,
	GATTRIB17 = 60,
	GATTRIB18 = 61,
	GATTRIB19 = 62,
	GATTRIB20 = 63,
	GATTRIB21 = 64,
	GATTRIB22 = 65,
	GATTRIB23 = 66,
	GATTRIB24 = 67,
	GATTRIB25 = 68,
	GATTRIB26 = 69,
	GATTRIB27 = 70,
	GATTRIB28 = 71,
	GATTRIB29 = 72,
	GATTRIB30 = 73,

	// 4.x+
	CLASS = 74,

	// 2.3+
	X2 = 75,
	Y2 = 76,
	Z2 = 77,

	COUNT
};
constexpr int NPCPROP_COUNT = static_cast<int>(NPCProp::COUNT);

inline constexpr std::array<NPCProp, 10> NPCSaveProps = {NPCProp::SAVE0, NPCProp::SAVE1, NPCProp::SAVE2, NPCProp::SAVE3, NPCProp::SAVE4, NPCProp::SAVE5, NPCProp::SAVE6, NPCProp::SAVE7, NPCProp::SAVE8, NPCProp::SAVE9};

// clang-format off

/// @brief NPCProp::VISFLAGS values.
enum class NPCVisFlags : uint8_t
{
	HIDDEN			= 0b0000'0000,

	VISIBLE			= 0b0000'0001,
	DRAWOVERPLAYER	= 0b0000'0010,
	DRAWUNDERPLAYER	= 0b0000'0100,
	TIMERSHOW		= 0b0000'1000,
	CREATED			= 0b0001'0000,
	UNKNOWNBIT6		= 0b0010'0000,	// layer gets set to 0 if neither UNKNOWNBIT6 | DRAWOVERPLAYER | DRAWUNDERPLAYER, maybe light layer?
	MALE			= 0b0100'0000,
};

/// @brief NPCProp::BLOCKFLAGS values.
enum class NPCBlockFlags : uint8_t
{
	BLOCK			= 0b0000'0000,
	NOBLOCK			= 0b0000'0001,
	CANBECARRIED	= 0b0000'0010,
	CANBEPULLED		= 0b0000'0100,
	CANBEPUSHED		= 0b0000'1000,
};

/// @brief NPC Move options
enum class NPCMoveFlags : uint8_t
{
	NOCACHE			= 0b0000'0000,
	CACHE			= 0b0000'0001,
	APPEND			= 0b0000'0010,
	BLOCKCHECK		= 0b0000'0100,
	EVENTWHENDONE	= 0b0000'1000,
	APPLYDIR		= 0b0001'0000,
};

// clang-format on

/// @brief NPC warp restrictions
///
/// NPCs defaults to ALLOWED since classic mode NPCs could be carried between levels.
/// If an NPC-Server is present, the default is NOTALLOWED.
enum class NPCWarpRestrictions
{
	ALLOWED,
	NOTALLOWED,
	ONLYOVERWORLD,
};

/// @brief NPC storage types.
enum class NPCStorageType
{
	/// @brief NPC stored in the level.
	LEVEL,

	/// @brief NPC stored in the database.
	DATABASE
};

inline constexpr auto NPCTYPE_LOCAL = "LOCALN"sv;
inline constexpr auto NPCTYPE_OBJECT = "OBJECT"sv;
inline constexpr auto NPCTYPE_ITEM = "ITEM"sv;
inline constexpr auto NPCTYPE_CONTROL = "CONTROL"sv;

//----------------------------

/// @brief Holds the results of a move operation.
struct NPCMove
{
	/// @brief The start position of the movement.
	PixelPosition origin;

	/// @brief The end position of the movement.
	PixelPosition destination;

	/// @brief How many milliseconds have elapsed since the start of the movement.
	std::chrono::milliseconds elapsed = 0ms;

	/// @brief How many milliseconds the movement should take.
	std::chrono::milliseconds duration = 0ms;

	/// @brief The time the movement was created.
	clock::time_point modTime;

	/// @brief The set options for the movement.
	std::bitset<6> options;

	/// @brief Callback function to execute when the movement is complete.
	std::function<void()> onComplete;

	static constexpr int cacheNearbyMovement = 0; // Value: 1
	static constexpr int appendMovement = 1;      // Value: 2
	static constexpr int blockCheck = 2;          // Value: 4
	static constexpr int informWhenDone = 3;      // Value: 8
	static constexpr int applyDirection = 4;      // Value: 16
	static constexpr int moveDirBlockCheck = 5;   // Value: 32 - GR extension

	/// @brief Returns the current interpolated pixel position based on elapsed time.
	/// @return A PixelPosition representing the current position interpolated between the origin and destination, based on the elapsed time.
	[[nodiscard]] PixelPosition getCurrentPosition() const noexcept
	{
		if (elapsed >= duration)
			return destination;

		const double percent = static_cast<double>(elapsed.count()) / static_cast<double>(duration.count());
		const auto lerpX = std::lerp(origin.x(), destination.x(), percent);
		const auto lerpY = std::lerp(origin.y(), destination.y(), percent);
		return {static_cast<int32_t>(lerpX), static_cast<int32_t>(lerpY)};
	}
};

//----------------------------

class NPC
{
	friend class FlatFileNPCLoader;

public:
	NPC(NPCID id, NPCStorageType storageType);
	~NPC();

public:
	/// @brief Sets the NPC's starting mod time.
	/// @param fromWhen The mod time to set.
	void setInitialModTime(clock::time_point fromWhen);

	/// @brief Records the current state as the initial state of the NPC.
	[[a::inline]] void recordInitialState();

	/// @brief Resets the NPC to its initial state.
	void resetToInitialState();

public:
	bool warp(const LevelPtr& destinationLevel, std::optional<PixelPosition> position = std::nullopt);
	void setLevel(const LevelPtr& newLevel);
	void addShowImg(uint8_t index, ShowImg&& showImg);
	CString getShowImagesPacket(std::optional<clock::time_point> fromWhen = std::nullopt) const noexcept;
	void sendShowImagesToPlayer(const PlayerPtr& player, std::optional<clock::time_point> fromWhen = std::nullopt) const noexcept;
	void sendAllShowImagesToLevel(std::optional<clock::time_point> fromWhen = std::nullopt) const noexcept;
	void addMoveToQueue(const LocalPixelPosition& moveDelta, float durationInSeconds, uint8_t options);
	void processMoveQueue(std::chrono::milliseconds deltaTime);
	std::pair<CString, CString> getMoveQueuePacketData(std::optional<clock::time_point> fromWhen = std::nullopt) const noexcept;
	void sendMoveQueueToPlayer(const PlayerPtr& player, std::optional<clock::time_point> fromWhen = std::nullopt) const noexcept;
	void sendMoveQueueToLevel(const LevelPtr& targetLevel, std::optional<clock::time_point> fromWhen = std::nullopt) const noexcept;
	void sendMoveQueueToLevel(const LevelPtr& targetLevel, const std::pair<CString, CString>& queue) const noexcept;
	void sendMoveQueueUpdatesToLevel(const LevelPtr& targetLevel) const noexcept;
	void refreshModTimes(clock::time_point fromWhen) noexcept;

public:
	void hurt(int8_t damageInHalves, std::optional<ScriptEventType> damageEventType = std::nullopt, const std::optional<ScriptObject>& source = std::nullopt, std::optional<CarryObjectType> hitByType = std::nullopt);
	void hurtAndPush(int8_t damageInHalves, const PixelPosition& pushOrigin, std::optional<ScriptEventType> damageEventType = std::nullopt, const std::optional<ScriptObject>& source = std::nullopt, std::optional<CarryObjectType> hitByType = std::nullopt);

public:
	[[a::inline]] const std::string& getWeaponName() const noexcept;
	[[a::inline]] bool isCharacter() const noexcept;
	[[a::inline]] bool hasShape() const noexcept;
	[[a::inline]] bool hasImage() const noexcept;
	[[a::inline]] bool isCreated() const noexcept;
	[[a::inline]] bool isBlocking() const noexcept;
	[[a::inline]] bool isVisible() const noexcept;
	[[a::inline]] bool isSparringZone() const noexcept;
	[[a::inline]] PixelDimension getComputedShape() const noexcept;
	[[a::inline]] PixelRectangleArea getBoundingBox() const noexcept;
	[[a::inline]] PixelRectangleArea getCollisionBoundingBox() const noexcept;
	[[a::inline]] PixelRectangleArea getEventBoundingBox() const noexcept;
	[[a::inline]] PixelPosition getGlobalPosition() const noexcept;
	[[a::inline]] LocalPixelPosition getLocalPosition() const noexcept;
	[[a::inline]] TilePosition getTilePosition() const noexcept;
	[[a::inline]] PixelPosition getCenterPosition() const noexcept;
	double getCalculatedTileZ() const noexcept;
	std::string getLevelName() const;
	std::shared_ptr<Level> getLevel() const;
	std::vector<std::string> getVariableDump() const;

public:
	void executeEvents(ScriptEventQueue& events, const ScriptObject& source) const;
	void setScript(const Script& script);
	void setScript(std::string_view script);
	Script& getScript() noexcept { return m_script; }
	const Script& getScript() const noexcept { return m_script; }
	std::string getClientSideScript() const;
	std::string getJoinedClassesList() const;
	[[a::inline]] std::generator<std::shared_ptr<ScriptClass>> getJoinedClasses() const;
	bool hasJoinedClass(std::string_view className) const;
	void setJoinedClasses(std::string_view classes);
	void joinClass(std::string_view className);
	void leaveClass(std::string_view className);
	void sendScriptUpdatesToLevel(clock::time_point fromWhen) const;
	void constructScriptParameters();
	string_map<GameVariable> scriptParameters;

protected:
	void updateScriptClass(ScriptClass* scriptClass);

public:
	/// @brief Records the current modification time of all properties.
	[[a::inline]] void recordCurrentPropModTime();

	/// @brief Checks if the NPC property was modified since the last call to recordCurrentPropModTime.
	[[nodiscard]] [[a::inline]] bool wasPropModified(NPCProp prop) const noexcept;

	/// @brief Constructs a PropertyContainer for NPCProp P with the given values.
	/// @tparam P The NPCProp that determines the type of container to construct.
	/// @param values The values to pass to the container's constructor.
	/// @return A property container for the specified NPCProp P.
	template<NPCProp P, typename... Args>
	[[a::inline]] static PropertyContainer auto constructPropFor(Args... values);

	/// @brief Constructs a PropertyContainer for NPCProp prop with the given values.
	/// @param prop The NPCProp that determines the type of container to construct.
	/// @return A shared pointer to the constructed property's base class.
	static std::shared_ptr<PropertyBase> constructPropFor(NPCProp prop) ;

	/// @brief Gets the property container for NPCProp P.
	/// @tparam P The NPCProp that determines the type of container to get.
	/// @return A property container for the specified NPCProp P.
	template<NPCProp P>
	[[a::inline]] PropertyContainer auto getProp() const;

	/// @brief Gets the property container for NPCProp P.
	/// @param prop The NPCProp that determines the type of container to get.
	/// @return A shared pointer to the constructed property's base class.
	std::shared_ptr<PropertyBase> getProp(NPCProp prop) const;

	/// @brief Sets a property value for a player and returns the result of the operation.
	/// @tparam P The type of the player property to set.
	/// @param setBy Specifies who is setting the property. Defaults to SetBy::CLIENT.
	/// @param prop A property container that contains the value to set.
	/// @return A SetResults value indicating the outcome of the property set operation.
	template<NPCProp P>
	[[a::inline]] SetResults setProp(SetBy setBy, PropertyContainer auto prop);

	/// @brief Sets a property value for a player with the given values and returns the result of the operation.
	/// @tparam P The NPCProp that determines the type of property to set.
	/// @param setBy Specifies who is setting the property. Defaults to SetBy::CLIENT.
	/// @param values The values to pass to the property container's constructor.
	/// @return A SetResults value indicating the outcome of the property set operation.
	template<NPCProp P, typename... Args>
	[[a::inline]] SetResults setPropWith(SetBy setBy, Args... values);

	/// @brief Sets a property for a player and returns the result of the operation.
	/// @param prop The player property to set.
	/// @param setBy Indicates who is setting the property. Defaults to SetBy::CLIENT.
	/// @param base A shared pointer to the base property value to assign.
	/// @return A SetResults value indicating the outcome of the property set operation.
	SetResults setProp(NPCProp prop, SetBy setBy, const std::shared_ptr<PropertyBase>& base);

	/// @brief Sends the results of setting a property across the network.
	/// @param results A list of SetResults results to send.
	template<typename... Results>
		requires AllSameAs<SetResults, Results...>
	[[a::inline]] void sendPropsFromResults(const Results&... results);

	/// @brief Sends the results of setting properties across the network.
	/// @param results A range of SetResults results to send.
	[[a::inline]] void sendPropsFromResults(std::ranges::forward_range auto&& results);

	/// @brief Sends the results of setting a property across the network.
	/// @param source The player that is the source of the property change.
	/// @param results A list of SetResults results to send.
	template<typename... Results>
		requires AllSameAs<SetResults, Results...>
	[[a::inline]] void sendPropsFromResults(const PlayerPtr& source, const Results&... results);

	/// @brief Sends the results of setting properties across the network.
	/// @param source The player that is the source of the property change.
	/// @param results A range of SetResults results to send.
	[[a::inline]] void sendPropsFromResults(const PlayerPtr& source, std::ranges::forward_range auto&& results);

protected:
	SetResults setProp(NPCProp prop, SetBy setBy, PropertyBase* base);
	void sendPropsFromSendResults(PropertySendResults& results, const PlayerPtr& source = nullptr) const;

public:
	/// @brief Sets properties from a packet string.
	/// @param packet A packet that contains property data.
	/// @param source Indicates who is setting the properties.
	void setPropsFromPacket(CString& packet, const PlayerPtr& source = nullptr);

	CString getModifiedPropsPacket() const;
	CString getAllPropsPacket(std::optional<clock::time_point> newTime = std::nullopt) const;

	template<NPCProp... Props>
	[[a::inline]] CString getPropsPacketFor() const;

public:
	void testForLinks(SetResults& result);
	void testForTouch(SetResults& result);

public:
	const NPCID id;
	const NPCStorageType storageType;
	std::optional<size_t> indexInLevelFile;
	std::string level;
	std::string groupName;
	std::string name;
	std::string scripter;
	std::string scriptType;
	std::string image;
	Character character;
	PixelDimension shape;
	ImagePartRectangle imagePart;
	uint8_t visFlags = PROPID(NPCVisFlags::VISIBLE);
	uint8_t blockFlags = PROPID(NPCBlockFlags::BLOCK);
	float hurtX = 0.0f;
	float hurtY = 0.0f;
	bool noPlayerOnWall = false;
	bool allowServerDamageReactions = false;
	std::array<uint8_t, 10> saves{};
	std::chrono::milliseconds timeout = 0ms;
	NPCWarpRestrictions warpRestrictions = NPCWarpRestrictions::ALLOWED;
	std::array<std::optional<clock::time_point>, NPCPROP_COUNT> modTime;
	clock::time_point lastUpdateTime;
	clock::time_point lastSaveTime;
	ScriptContainer scripting;
	std::unordered_map<uint8_t, ShowImg> showImgList;
	std::deque<NPCMove> moveQueue;
	clock::time_point lastMoveQueueSentTime;

	// If true, we will not process timeouts on the NPC server.
	// We will still handle other events, though.
	bool sleeping = false;

private:
	Server* m_server;

	std::array<std::optional<clock::time_point>, NPCPROP_COUNT> m_savedModTime;
	bool m_warping = false;
	bool m_blockPositionUpdates = false;
	bool m_sparringzone = false;
	mutable bool m_hadShowImgs = false;

	Script m_script;
	mutable std::vector<std::pair<EventHandle, std::weak_ptr<ScriptClass>>> m_joinedClasses;

	std::optional<size_t> m_initialIndexInLevelFile;
	std::string m_initialLevel;
	std::weak_ptr<Level> m_currentLevel;
	MapPosition m_initialMapPosition;
	Character m_initialCharacter;
	std::string m_weaponName;
};

using NPCPtr = std::shared_ptr<NPC>;
using NPCWeakPtr = std::weak_ptr<NPC>;

//----------------------------

inline const std::string& NPC::getWeaponName() const noexcept
{
	return m_weaponName;
}

inline bool NPC::isCharacter() const noexcept
{
	return image == "#c#";
}

inline bool NPC::hasShape() const noexcept
{
	return shape.width() != 0 || shape.height() != 0 || isCharacter();
}

inline bool NPC::hasImage() const noexcept
{
	return !image.empty() && image != "-";
}

inline bool NPC::isCreated() const noexcept
{
	return (visFlags & ENUM(NPCVisFlags::CREATED)) != 0;
}

inline bool NPC::isBlocking() const noexcept
{
	return !(blockFlags & ENUM(NPCBlockFlags::NOBLOCK));
}

inline bool NPC::isVisible() const noexcept
{
	return (visFlags & ENUM(NPCVisFlags::VISIBLE)) != 0;
}

inline bool NPC::isSparringZone() const noexcept
{
	return m_sparringzone;
}

inline std::generator<std::shared_ptr<ScriptClass>> NPC::getJoinedClasses() const
{
	// clang-format off
	// ReSharper disable once CppLocalVariableMayBeConst
	auto filter = m_joinedClasses
		| std::views::transform([](const auto& pair) { return pair.second.lock(); })
		| std::views::filter([](const auto& scriptClass) { return scriptClass != nullptr; });
	for (auto scriptClass : filter)
		co_yield scriptClass;
	// clang-format on
}

inline void NPC::recordCurrentPropModTime()
{
	m_savedModTime = modTime;
}

inline bool NPC::wasPropModified(const NPCProp prop) const noexcept
{
	return m_savedModTime[ENUM(prop)] != modTime[ENUM(prop)];
}

inline void NPC::recordInitialState()
{
	m_initialIndexInLevelFile = indexInLevelFile;
	m_initialLevel = level;
	m_initialCharacter = character;
}

inline PixelDimension NPC::getComputedShape() const noexcept
{
	// Characters have a shape of 3 tiles in all directions.
	if (isCharacter()) // && (shape.width() == 0 || shape.height() == 0))
		return {48, 48, 48};

	return shape;
}

inline PixelRectangleArea NPC::getBoundingBox() const noexcept
{
	return {getGlobalPosition(), getComputedShape()};
}

inline PixelRectangleArea NPC::getCollisionBoundingBox() const noexcept
{
	// If the NPC is invisible or has the NOBLOCK flag, it has no collision bounding box.
	if (!isVisible() || !isBlocking())
		return {{std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::min(), 0}, {0, 0, 0}};

	// Character NPCs have a specific bounding box.
	// It is a 2x2 square centered on the character's feet, with a height of 3 tiles.
	if (isCharacter())
		return {getGlobalPosition().translate(8, 16), {32, 32, 48}};

	return {getGlobalPosition(), shape};
}

inline PixelRectangleArea NPC::getEventBoundingBox() const noexcept
{
	// If the NPC is invisible, it doesn't get events.
	if (!isVisible())
		return {{std::numeric_limits<int32_t>::min(), std::numeric_limits<int32_t>::min(), 0}, {0, 0, 0}};

	// Character NPCs have a specific bounding box.
	// It is a 2x2 square centered on the character's feet, with a height of 3 tiles.
	if (isCharacter())
		return {getGlobalPosition().translate(8, 16), {32, 32, 48}};

	return {getGlobalPosition(), shape};
}

inline PixelPosition NPC::getGlobalPosition() const noexcept
{
	auto pos = character.getGlobalPosition();
	pos.z() = static_cast<int32_t>(getCalculatedTileZ() * 16);
	return pos;
}

inline LocalPixelPosition NPC::getLocalPosition() const noexcept
{
	auto pos = character.getLocalPosition();
	pos.z() = static_cast<int16_t>(getCalculatedTileZ() * 16);
	return pos;
}

inline TilePosition NPC::getTilePosition() const noexcept
{
	auto pos = character.getTilePosition();
	pos.z() = static_cast<float>(getCalculatedTileZ());
	return pos;
}

inline PixelPosition NPC::getCenterPosition() const noexcept
{
	if (isCharacter())
		return getGlobalPosition().translate(24, 32);

	const auto computedShape = getComputedShape();
	return getGlobalPosition().translate(computedShape.width() / 2, computedShape.height() / 2);
}

//----------------------------

// clang-format off

// Defines the mapping of NPCProp to PropertyContainer.
#define FOR_LIST_OF_NPC_PROPS(DO) \
	DO(NPCProp::IMAGE,		PropertyString,				image) \
	DO(NPCProp::SCRIPT,		PropertyGS1Script,			getClientSideScript()) \
	DO(NPCProp::X,			PropertyTileCoordinate,		character.localPixelX) \
	DO(NPCProp::Y,			PropertyTileCoordinate,		character.localPixelY) \
	DO(NPCProp::HALFHEARTS,	PropertyNumeric<GBYTE1>,	character.hitpointsInHalves) \
	DO(NPCProp::GRALATS,	PropertyNumeric<GBYTE3>,	character.gralats) \
	DO(NPCProp::ARROWS,		PropertyNumeric<GBYTE1>,	character.arrows) \
	DO(NPCProp::BOMBS,		PropertyNumeric<GBYTE1>,	character.bombs) \
	DO(NPCProp::GLOVEPOWER,	PropertyNumeric<GBYTE1>,	character.glovePower) \
	DO(NPCProp::BOMBPOWER,	PropertyNumeric<GBYTE1>,	character.bombPower) \
	DO(NPCProp::SWORDIMAGE,	PropertySwordPower,			character.swordImage, character.swordPower) \
	DO(NPCProp::SHIELDIMAGE,PropertyShieldPower,		character.shieldImage, character.shieldPower) \
	DO(NPCProp::GANI,		PropertyGaniOrBowGif,		character.gani, character.bowPower, character.bowImage) \
	DO(NPCProp::VISFLAGS,	PropertyNumeric<GBYTE1>,	visFlags) \
	DO(NPCProp::BLOCKFLAGS, PropertyNumeric<GBYTE1>,	blockFlags) \
	DO(NPCProp::MESSAGE,	PropertyString,				character.chatMessage) \
	DO(NPCProp::HURTDXDY,	PropertyHurtDxDy<>,			character.hurtPushDeltaInHalfPixels[0], character.hurtPushDeltaInHalfPixels[1]) \
	DO(NPCProp::ID,			PropertyNumeric<GBYTE3>,	id) \
	DO(NPCProp::SPRITE,		PropertySprite,				character.sprite, character.direction) \
	DO(NPCProp::COLORS,		PropertyColors<true>,		character.colors) \
	DO(NPCProp::NICKNAME,	PropertyString,				character.nickName) \
	DO(NPCProp::HORSEIMAGE,	PropertyString,				character.horseImage) \
	DO(NPCProp::HEADIMAGE,	PropertyHeadGif,			character.headImage) \
	DO(NPCProp::SAVE0,		PropertyNumeric<GBYTE1>,	saves[0]) \
	DO(NPCProp::SAVE1,		PropertyNumeric<GBYTE1>,	saves[1]) \
	DO(NPCProp::SAVE2,		PropertyNumeric<GBYTE1>,	saves[2]) \
	DO(NPCProp::SAVE3,		PropertyNumeric<GBYTE1>,	saves[3]) \
	DO(NPCProp::SAVE4,		PropertyNumeric<GBYTE1>,	saves[4]) \
	DO(NPCProp::SAVE5,		PropertyNumeric<GBYTE1>,	saves[5]) \
	DO(NPCProp::SAVE6,		PropertyNumeric<GBYTE1>,	saves[6]) \
	DO(NPCProp::SAVE7,		PropertyNumeric<GBYTE1>,	saves[7]) \
	DO(NPCProp::SAVE8,		PropertyNumeric<GBYTE1>,	saves[8]) \
	DO(NPCProp::SAVE9,		PropertyNumeric<GBYTE1>,	saves[9]) \
	DO(NPCProp::ALIGNMENT,	PropertyNumeric<GBYTE1>,	character.ap) \
	DO(NPCProp::IMAGEPART,	PropertyImagePart,			imagePart) \
	DO(NPCProp::BODYIMAGE,	PropertyString,				character.bodyImage) \
	DO(NPCProp::GATTRIB1,	PropertyString,				character.ganiAttributes[0]) \
	DO(NPCProp::GATTRIB2,	PropertyString,				character.ganiAttributes[1]) \
	DO(NPCProp::GATTRIB3,	PropertyString,				character.ganiAttributes[2]) \
	DO(NPCProp::GATTRIB4,	PropertyString,				character.ganiAttributes[3]) \
	DO(NPCProp::GATTRIB5,	PropertyString,				character.ganiAttributes[4]) \
	DO(NPCProp::GMAPLEVELX,	PropertyNumeric<GBYTE1>,	character.mapX) \
	DO(NPCProp::GMAPLEVELY,	PropertyNumeric<GBYTE1>,	character.mapY) \
	DO(NPCProp::Z,			PropertyTileCoordinateZ,	character.localPixelZ) \
	DO(NPCProp::GATTRIB6,	PropertyString,				character.ganiAttributes[5]) \
	DO(NPCProp::GATTRIB7,	PropertyString,				character.ganiAttributes[6]) \
	DO(NPCProp::GATTRIB8,	PropertyString,				character.ganiAttributes[7]) \
	DO(NPCProp::GATTRIB9,	PropertyString,				character.ganiAttributes[8]) \
	DO(NPCProp::UNKNOWN48,	PropertyVoid) \
	DO(NPCProp::SCRIPTER,	PropertyString,				scripter) \
	DO(NPCProp::NAME,		PropertyString,				name) \
	DO(NPCProp::TYPE,		PropertyString,				scriptType) \
	DO(NPCProp::LEVEL,		PropertyString,				getLevelName()) \
	DO(NPCProp::GATTRIB10,	PropertyString,				character.ganiAttributes[9]) \
	DO(NPCProp::GATTRIB11,	PropertyString,				character.ganiAttributes[10]) \
	DO(NPCProp::GATTRIB12,	PropertyString,				character.ganiAttributes[11]) \
	DO(NPCProp::GATTRIB13,	PropertyString,				character.ganiAttributes[12]) \
	DO(NPCProp::GATTRIB14,	PropertyString,				character.ganiAttributes[13]) \
	DO(NPCProp::GATTRIB15,	PropertyString,				character.ganiAttributes[14]) \
	DO(NPCProp::GATTRIB16,	PropertyString,				character.ganiAttributes[15]) \
	DO(NPCProp::GATTRIB17,	PropertyString,				character.ganiAttributes[16]) \
	DO(NPCProp::GATTRIB18,	PropertyString,				character.ganiAttributes[17]) \
	DO(NPCProp::GATTRIB19,	PropertyString,				character.ganiAttributes[18]) \
	DO(NPCProp::GATTRIB20,	PropertyString,				character.ganiAttributes[19]) \
	DO(NPCProp::GATTRIB21,	PropertyString,				character.ganiAttributes[20]) \
	DO(NPCProp::GATTRIB22,	PropertyString,				character.ganiAttributes[21]) \
	DO(NPCProp::GATTRIB23,	PropertyString,				character.ganiAttributes[22]) \
	DO(NPCProp::GATTRIB24,	PropertyString,				character.ganiAttributes[23]) \
	DO(NPCProp::GATTRIB25,	PropertyString,				character.ganiAttributes[24]) \
	DO(NPCProp::GATTRIB26,	PropertyString,				character.ganiAttributes[25]) \
	DO(NPCProp::GATTRIB27,	PropertyString,				character.ganiAttributes[26]) \
	DO(NPCProp::GATTRIB28,	PropertyString,				character.ganiAttributes[27]) \
	DO(NPCProp::GATTRIB29,	PropertyString,				character.ganiAttributes[28]) \
	DO(NPCProp::GATTRIB30,	PropertyString,				character.ganiAttributes[29]) \
	DO(NPCProp::CLASS,		PropertyLongString,			getJoinedClassesList()) \
	DO(NPCProp::X2,			PropertyPixelCoordinate,	character.localPixelX) \
	DO(NPCProp::Y2,			PropertyPixelCoordinate,	character.localPixelY) \
	DO(NPCProp::Z2,			PropertyPixelCoordinateZ,	character.localPixelZ)

// clang-format on

//----------------------------

template<NPCProp P, typename... Args>
PropertyContainer auto NPC::constructPropFor(Args... values)
{
	FOR_LIST_OF_NPC_PROPS(RETURN_CONSTRUCTPROPSFOR_CONSTEXPR);
	throw std::invalid_argument("Invalid NPCProp type in constructPropFor");
}

template<NPCProp P>
PropertyContainer auto NPC::getProp() const
{
	FOR_LIST_OF_NPC_PROPS(RETURN_GETPROP_CONSTEXPR);
	throw std::invalid_argument("Invalid NPCProp type in getProp");
}

template<NPCProp P>
SetResults NPC::setProp(const SetBy setBy, PropertyContainer auto prop)
{
	return setProp(P, setBy, &prop);
}

template<NPCProp P, typename... Args>
SetResults NPC::setPropWith(const SetBy setBy, Args... values)
{
	return setProp<P>(setBy, constructPropFor<P>(values...));
}

template<typename... Results>
	requires AllSameAs<SetResults, Results...>
void NPC::sendPropsFromResults(const Results&... results)
{
	PropertySendResults send_results;
	(send_results.emplace_back(results, nullptr), ...);
	sendPropsFromSendResults(send_results);
}

void NPC::sendPropsFromResults(std::ranges::forward_range auto&& results)
{
	PropertySendResults send_results;
	auto results_range = results | std::views::transform([](const SetResults& results)
	{
		return std::make_pair(results, nullptr);
	});
	for (const auto& r : results_range)
		send_results.emplace_back(r);

	sendPropsFromSendResults(send_results);
}

template<typename... Results>
	requires AllSameAs<SetResults, Results...>
void NPC::sendPropsFromResults(const PlayerPtr& source, const Results&... results)
{
	PropertySendResults send_results;
	(send_results.emplace_back(results, nullptr), ...);
	sendPropsFromSendResults(send_results, source);
}

void NPC::sendPropsFromResults(const PlayerPtr& source, std::ranges::forward_range auto&& results)
{
	PropertySendResults send_results;
	auto results_range = results | std::views::transform([](const SetResults& sr)
	{
		return std::make_pair(sr, nullptr);
	});
	for (const auto& r : results_range)
		send_results.emplace_back(r);

	sendPropsFromSendResults(send_results, source);
}

template<NPCProp... Props>
inline CString NPC::getPropsPacketFor() const
{
	CString packet;
	((packet >> (char)Props << getProp<Props>().serialize()), ...);
	return packet;
}

////////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal

#endif // NPC_H
