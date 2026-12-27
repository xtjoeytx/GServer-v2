#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <functional>
#include <map>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

#include <BabyDI.h>
#include <CString.h>

#include <Server.h>
#include <object/Character.h>
#include <scripting/ScriptContainers.h>
#include <utilities/CommonTypes.h>
#include <utilities/Extents.h>
#include <utilities/PropertySerializers.h>

////////////////////////////////////////////////////////////////////////////////
namespace preagonal::props
{
////////////////////////////////////////////////////////////////////////////////

static ServerGeneration getServerGeneration()
{
	const auto server = BabyDI::Get<Server>();
	return server->Generation;
}

bool isModernGeneration()
{
	const auto server = BabyDI::Get<Server>();
	return server->Generation == ServerGeneration::MODERN;
}

bool isNewWorldMode()
{
	const auto server = BabyDI::Get<Server>();
	return server->isNewWorldMode();
}

bool exBodyColorsEnabled()
{
	const auto server = BabyDI::Get<Server>();
	return server->cached.enableExBodyColors.getValue();
}

static void sanitizeString(std::string& value)
{
	string::trimMutate(value);
	string::eraseCharsMutate(value, "\r"sv);
	std::ranges::replace(value, '\n', '\xa7');
}

static void sanitizeStringKeepNewlines(std::string& value)
{
	string::trimMutate(value);
	string::eraseCharsMutate(value, "\r"sv);
	std::ranges::replace(value, '\n', '\xa7');
}

////////////////////////////////////////////////////////////////////////////////

// -----------------------------------------------
// PropertyString

CString PropertyString::serialize() const
{
	const auto len = std::clamp(value.length(), 0ZU, MAX_LENGTH_BEFORE_OVERFLOW);
	return CString() >> (char)len << std::string_view{value}.substr(0, len);
}

void PropertyString::deserialize(CString& data)
{
	value = data.readChars(data.readGUChar());
}

void PropertyString::apply(const GameValue& gameValue)
{
	value = gameValue.getCopy<std::string>().value_or(""s);
	sanitize();
}

void PropertyString::sanitize()
{
	sanitizeString(value);
}

std::format_context::iterator PropertyString::format(std::format_context& ctx) const
{
	return std::format_to(ctx.out(), "value: {}", value.empty() ? "(empty)" : value);
}

// -----------------------------------------------
// PropertyLongString

CString PropertyLongString::serialize() const
{
	const auto len = std::clamp(value.length(), 0ZU, 28767ZU);
	return CString() >> (short)len << std::string_view{value}.substr(0, len);
}

void PropertyLongString::deserialize(CString& data)
{
	value = data.readChars(data.readGUShort());
}

// -----------------------------------------------
// PropertySwordPower

CString PropertySwordPower::serialize() const
{
	const auto powerVal = power.value_or(0);
	if (powerVal == 0)
		return CString() >> (char)0;
	if (powerVal > 0 && powerVal <= 4 && image.empty())
		return CString() >> (char)powerVal;

	const auto len = std::clamp(image.length(), 0ZU, Limits::SwordImageLength);
	return CString() >> (char)(powerVal + 30) >> (char)len << std::string_view{image}.substr(0, len);
}

void PropertySwordPower::deserialize(CString& data)
{
	int8_t powerVal = 0;
	data.readGInto(powerVal);
	if (powerVal < 30)
	{
		powerVal = Limits::applySwordPower(powerVal);

		// For older clients, we use a default image name.
		if (powerVal > 0 && powerVal <= 4)
			image = std::format("sword{}.{}", powerVal, Limits::defaultImageExtension());
		else image.clear();

		power = powerVal;
		return;
	}

	// If the power is 30 or more, its sword power + custom image.
	powerVal = Limits::applySwordPower(static_cast<int8_t>(powerVal - 30));
	power = powerVal;

	// Read the image name.
	image = data.readChars(data.readGUChar());

	// If there is no extension, add it.
	if (!image.contains('.'))
	{
		image += '.';
		image += Limits::defaultImageExtension();
	}
}

void PropertySwordPower::apply(const GameValue& gameValue)
{
	image = gameValue.getCopy<std::string>().value_or(""s);
	sanitize();
}

void PropertySwordPower::sanitize()
{
	sanitizeString(image);
}

std::format_context::iterator PropertySwordPower::format(std::format_context& ctx) const
{
	if (power.value_or(0) > 0 && power.value_or(0) <= 4 && image.empty())
		return std::format_to(ctx.out(), "image: (preset {0}) sword{0}.{1}, power: {2}", power.value_or(0), Limits::defaultImageExtension(), power.value_or(0));
	if (power.has_value() && power.value() == 0)
		return std::format_to(ctx.out(), "image: (empty), power: 0");
	return std::format_to(ctx.out(), "image: {}, power: {}", (image.empty() ? "(empty)" : image), power.value_or(0));
}

// -----------------------------------------------
// PropertyShieldPower

CString PropertyShieldPower::serialize() const
{
	const auto powerVal = power.value_or(0);
	if (powerVal == 0)
		return CString() >> (char)0;
	if (powerVal > 0 && powerVal <= 3 && image.empty())
		return CString() >> (char)powerVal;

	const auto len = std::clamp(image.length(), 0ZU, Limits::ShieldImageLength);
	return CString() >> (char)(powerVal + 10) >> (char)len << std::string_view{image}.substr(0, len);
}

void PropertyShieldPower::deserialize(CString& data)
{
	uint8_t powerVal = 0;
	data.readGInto(powerVal);
	if (powerVal < 10)
	{
		powerVal = Limits::applyShieldPower(powerVal);

		// For older clients, we use a default image name.
		if (powerVal > 0 && powerVal <= 4)
			image = std::format("shield{}.{}", powerVal, Limits::defaultImageExtension());
		else image.clear();

		power = powerVal;
		return;
	}

	// If the power is 10 or more, its shield power + custom image.
	powerVal = Limits::applyShieldPower(powerVal - 10);
	power = powerVal;

	// This fixes an odd bug with the 1.41 client.
	if (data.bytesLeft() == 0) return;

	// Read the image name.
	image = data.readChars(data.readGUChar());

	// If there is no extension, add it.
	if (!image.contains('.'))
	{
		image += '.';
		image += Limits::defaultImageExtension();
	}
}

void PropertyShieldPower::apply(const GameValue& gameValue)
{
	image = gameValue.getCopy<std::string>().value_or(""s);
	sanitize();
}

void PropertyShieldPower::sanitize()
{
	sanitizeString(image);
}

std::format_context::iterator PropertyShieldPower::format(std::format_context& ctx) const
{
	if (power.value_or(0) > 0 && power.value_or(0) <= 3 && image.empty())
		return std::format_to(ctx.out(), "image: (preset {0}) shield{0}.{1}, power: {2}", power.value_or(0), Limits::defaultImageExtension(), power.value_or(0));
	if (power.has_value() && power.value() == 0)
		return std::format_to(ctx.out(), "image: (empty), power: 0");
	return std::format_to(ctx.out(), "image: {}, power: {}", (image.empty() ? "(empty)" : image), power.value_or(0));
}

// -----------------------------------------------
// PropertyGaniOrBowGif

CString PropertyGaniOrBowGif::serialize() const
{
	if (getServerGeneration() == ServerGeneration::CLASSIC)
	{
		static std::pair<std::string, uint8_t> empty{{}, 1};
		auto& [image, preset] = bowGif.has_value() ? *bowGif : empty;
		if (image.empty() && preset < 10)
			return CString() >> (char)preset;

		const auto len = std::clamp(image.length(), 0ZU, Limits::BowImageLength);
		return CString() >> (char)(10 + len) << std::string_view{image}.substr(0, len);
	}

	if (!gani.has_value())
		return CString() >> (char)0;

	const auto len = std::clamp(gani->length(), 0ZU, Limits::GaniLength);
	return CString() >> (char)len << std::string_view{*gani}.substr(0, len);
}

void PropertyGaniOrBowGif::deserialize(CString& data)
{
	// Gani for later clients.
	if (getServerGeneration() != ServerGeneration::CLASSIC)
	{
		gani = data.readChars(data.readGUChar());
	}
	// Graal 1.411 and earlier clients used BOWGIF instead of GANI.
	else
	{
		if (uint8_t preset = data.readGUChar(); preset < 10)
		{
			// If the preset is less than 10, its a bow preset.
			bowGif = std::make_pair(std::string(), preset);
		}
		else
		{
			// Otherwise, its a custom bow image.
			auto image = data.readChars(preset - 10);
			if (!image.isEmpty() && !image.contains('.'))
				image += ".gif";
			bowGif = std::make_pair(std::move(image), 0);
		}
	}
}

void PropertyGaniOrBowGif::apply(const GameValue& gameValue)
{
	if (getServerGeneration() == ServerGeneration::CLASSIC)
	{
		uint8_t currentBowPower = 1;
		if (bowGif.has_value())
			currentBowPower = bowGif.value().second;
		bowGif = std::make_pair(gameValue.getCopy<std::string>().value_or(""s), currentBowPower);
	}
	else
	{
		gani = gameValue.getCopy<std::string>().value_or(""s);
	}
	sanitize();
}

void PropertyGaniOrBowGif::sanitize()
{
	if (getServerGeneration() == ServerGeneration::CLASSIC)
	{
		if (bowGif.has_value())
			sanitizeString(bowGif.value().first);
	}
	else
	{
		if (gani.has_value())
			sanitizeString(gani.value());
	}
}

std::format_context::iterator PropertyGaniOrBowGif::format(std::format_context& ctx) const
{
	if (gani.has_value())
		return std::format_to(ctx.out(), "gani: {}", (gani.value().empty() ? "(empty)" : gani.value()));
	if (bowGif.has_value())
		return std::format_to(ctx.out(), "bowGif: {}, bowPower: {}", (bowGif.value().first.empty() ? "(empty)" : bowGif.value().first), bowGif.value().second);
	return std::format_to(ctx.out(), "(empty)");
}

// -----------------------------------------------
// PropertyHeadGif

CString PropertyHeadGif::serialize() const
{
	if (std::holds_alternative<uint8_t>(image))
	{
		const auto preset = std::min(static_cast<uint8_t>(99), std::get<uint8_t>(image));
		return CString() >> (char)preset;
	}

	auto& headImage = std::get<std::string>(image);
	const auto len = std::clamp(headImage.length(), 0ZU, Limits::HeadImageLength);
	return CString() >> (char)(100 + len) << std::string_view{headImage}.substr(0, len);
}

void PropertyHeadGif::deserialize(CString& data)
{
	auto length = data.readGUChar();
	if (length < 100)
	{
		image = length;
		return;
	}

	auto headImage = data.readChars(length - 100);
	if (!headImage.contains("."))
	{
		headImage += '.';
		headImage += Limits::defaultImageExtension();
	}

	image = headImage.toString();
}

void PropertyHeadGif::apply(const GameValue& gameValue)
{
	image = gameValue.getCopy<std::string>().value_or(""s);
	sanitize();
}

void PropertyHeadGif::sanitize()
{
	if (std::holds_alternative<std::string>(image))
		sanitizeString(std::get<std::string>(image));
}

std::format_context::iterator PropertyHeadGif::format(std::format_context& ctx) const
{
	if (std::holds_alternative<uint8_t>(image))
	{
		uint8_t preset = std::get<uint8_t>(image);
		return std::format_to(ctx.out(), "head: (preset {0}) head{0}.{1}", preset, Limits::defaultImageExtension());
	}
	else
	{
		auto& head = std::get<std::string>(image);
		return std::format_to(ctx.out(), "head: {}", (head.empty() ? "(empty)" : head));
	}
}

// -----------------------------------------------
// PropertyEloRating

CString PropertyEloRating::serialize() const
{
	const auto packed = ((static_cast<uint32_t>(rating) & 0xFFF) << 9) | (static_cast<uint32_t>(deviation) & 0x1FF);
	return CString().writeGInt(packed);
}

void PropertyEloRating::deserialize(CString& data)
{
	const uint32_t packed = data.readGInt();
	rating = static_cast<float>((packed >> 9) & 0xFFF);
	deviation = static_cast<float>(packed & 0x1FF);
}

void PropertyEloRating::apply(const GameValue& gameValue)
{
	const auto array = gameValue.get<std::vector<double>>();
	if (!array.has_value() || array.value().get().size() != 2)
	{
		rating = 0;
		deviation = 0;
		return;
	}

	auto& values = array.value().get();
	rating = static_cast<float>(values[0]);
	deviation = static_cast<float>(values[1]);
}

void PropertyEloRating::sanitize()
{
}

std::format_context::iterator PropertyEloRating::format(std::format_context& ctx) const
{
	return std::format_to(ctx.out(), "rating: {:.2f}, deviation: {:.2f}", rating, deviation);
}

// -----------------------------------------------
// PropertyAttachNPC

CString PropertyAttachNPC::serialize() const
{
	return CString() >> (char)type >> (int)npcId;
}

void PropertyAttachNPC::deserialize(CString& data)
{
	type = data.readGUChar();
	npcId = data.readGInt();
}

void PropertyAttachNPC::apply(const GameValue& gameValue)
{
	npcId = static_cast<NPCID>(gameValue.getCopy<double>().value_or(0));
}

void PropertyAttachNPC::sanitize()
{
}

std::format_context::iterator PropertyAttachNPC::format(std::format_context& ctx) const
{
	return std::format_to(ctx.out(), "type: {}, NPCID: {}", type, static_cast<uint32_t>(npcId));
}

// -----------------------------------------------
// PropertyPixelCoordinate

CString PropertyPixelCoordinate::serialize() const
{
	uint16_t val = static_cast<uint16_t>(std::abs(pixelCoordinate)) << 1;
	if (pixelCoordinate < 0)
		val |= 0x0001;
	return CString() >> (short)val;
}

void PropertyPixelCoordinate::deserialize(CString& data)
{
	const auto len = data.readGUShort();
	pixelCoordinate = static_cast<int16_t>(len >> 1);

	// If the first bit is 1, our pixelCoordinate is negative.
	if (static_cast<uint16_t>(len) & 0x0001)
		pixelCoordinate = static_cast<int16_t>(-pixelCoordinate);
}

void PropertyPixelCoordinate::apply(const GameValue& gameValue)
{
	pixelCoordinate = static_cast<int16_t>(gameValue.getCopy<double>().value_or(0) * 16);
}

void PropertyPixelCoordinate::sanitize()
{
}

std::format_context::iterator PropertyPixelCoordinate::format(std::format_context& ctx) const
{
	return std::format_to(ctx.out(), "pixel: {} (tile: {:.2f})", pixelCoordinate, static_cast<float>(pixelCoordinate) / 16.0f);
}

// -----------------------------------------------
// PropertyPixelCoordinateZ

void PropertyPixelCoordinateZ::fixCoordinate()
{
	if (pixelCoordinate.has_value() && (pixelCoordinate.value() < Character::ValidZRangePixels[0] || pixelCoordinate.value() > Character::ValidZRangePixels[1]))
		pixelCoordinate.reset();
}

CString PropertyPixelCoordinateZ::serialize() const
{
	uint16_t val = static_cast<uint16_t>(std::abs(pixelCoordinate.value_or(Character::InvalidZPixels))) << 1;
	if (pixelCoordinate.value_or(Character::InvalidZPixels) < 0)
		val |= 0x0001;
	return CString() >> (short)val;
}

void PropertyPixelCoordinateZ::deserialize(CString& data)
{
	const auto len = data.readGUShort();
	pixelCoordinate = static_cast<int16_t>(len >> 1);

	// If the first bit is 1, our pixelCoordinate is negative.
	if (static_cast<uint16_t>(len) & 0x0001)
		pixelCoordinate.value() = static_cast<int16_t>(-pixelCoordinate.value());

	fixCoordinate();
}

void PropertyPixelCoordinateZ::apply(const GameValue& gameValue)
{
	pixelCoordinate = static_cast<int16_t>(gameValue.getCopy<double>().value_or(0) * 16);
	fixCoordinate();
}

void PropertyPixelCoordinateZ::sanitize()
{
}

std::format_context::iterator PropertyPixelCoordinateZ::format(std::format_context& ctx) const
{
	if (!pixelCoordinate.has_value())
		return std::format_to(ctx.out(), "pixel: (not set) (tile: not set)");

	return std::format_to(ctx.out(), "pixel: {} (tile: {:.2f})", pixelCoordinate.value(), static_cast<float>(pixelCoordinate.value()) / 16.0f);
}

// -----------------------------------------------
// PropertyTileCoordinate

CString PropertyTileCoordinate::serialize() const
{
	CString result;

	// Full range is -16 to 111.5, excluding -11 since it would break the packet flow.
	auto clampedRange = std::clamp(pixelCoordinate, static_cast<int16_t>(-256), 1784_i16);
	if (clampedRange == static_cast<int16_t>(BAD_BYTE_CAUSES_PACKET_CORRUPTION_SIGNED / 2) * 16)
		clampedRange += 8;

	// Write.
	const auto halftile = static_cast<uint8_t>(clampedRange / 8);
	result.writeGCharUnsafe(halftile);
	return result;
}

void PropertyTileCoordinate::deserialize(CString& data)
{
	// Official client reads a uint8_t, converts to an integer, then subtracts 32.
	// CString currently cannot do that calculation correctly, so read it into a larger data type and subtract 256, if it should be a negative number.
	const auto read = data.readGUChar();
	int16_t halfTile = read;
	if (halfTile > static_cast<int16_t>(MAX_LENGTH_BEFORE_OVERFLOW))
		halfTile -= 256;

	pixelCoordinate = static_cast<int16_t>(halfTile * 8);
}

void PropertyTileCoordinate::apply(const GameValue& gameValue)
{
	pixelCoordinate = static_cast<int16_t>(gameValue.getCopy<double>().value_or(0) * 16);
}

void PropertyTileCoordinate::sanitize()
{
}

std::format_context::iterator PropertyTileCoordinate::format(std::format_context& ctx) const
{
	return std::format_to(ctx.out(), "tile: {:.2f} (pixel: {})", static_cast<float>(pixelCoordinate) / 16.0f, pixelCoordinate);
}

// -----------------------------------------------
// PropertyTileCoordinateZ

void PropertyTileCoordinateZ::fixCoordinate()
{
	if (pixelCoordinate.has_value() && (pixelCoordinate.value() < Character::ValidZRangePixels[0] || pixelCoordinate.value() > Character::ValidZRangePixels[1]))
		pixelCoordinate.reset();
}

CString PropertyTileCoordinateZ::serialize() const
{
	CString result;
	result.writeGCharUnsafe((pixelCoordinate.value_or(Character::InvalidZPixels) / 16) + 50);
	return result;
}

void PropertyTileCoordinateZ::deserialize(CString& data)
{
	pixelCoordinate = static_cast<int16_t>((data.readGUChar() - 50) * 16);
	fixCoordinate();
}

void PropertyTileCoordinateZ::apply(const GameValue& gameValue)
{
	pixelCoordinate = static_cast<int16_t>(gameValue.getCopy<double>().value_or(0) * 16);
	fixCoordinate();
}

void PropertyTileCoordinateZ::sanitize()
{
}

std::format_context::iterator PropertyTileCoordinateZ::format(std::format_context& ctx) const
{
	if (!pixelCoordinate.has_value())
		return std::format_to(ctx.out(), "tile: (not set) (pixel: not set)");
	return std::format_to(ctx.out(), "tile: {:.2f} (pixel: {})", static_cast<float>(pixelCoordinate.value()) / 16.0f, pixelCoordinate.value());
}

// -----------------------------------------------
// PropertyGS1Script

CString PropertyGS1Script::serialize() const
{
	return CString() >> (short)(script.length() > 0x705F ? 0x705F : script.length()) << std::string_view{script}.substr(0, 0x705F);
}

void PropertyGS1Script::deserialize(CString& data)
{
	const auto length = data.readGUShort();
	script = data.readChars(length);
}

void PropertyGS1Script::apply(const GameValue& gameValue)
{
	script = gameValue.getCopy<std::string>().value_or(""s);
	sanitize();
}

void PropertyGS1Script::sanitize()
{
	sanitizeStringKeepNewlines(script);
}

std::format_context::iterator PropertyGS1Script::format(std::format_context& ctx) const
{
	return std::format_to(ctx.out(), "script size: {}", script.size());
}

// -----------------------------------------------
// PropertyImagePart

CString PropertyImagePart::serialize() const
{
	return CString() >> (short)imagePart.position.x() >> (short)imagePart.position.y() >> (char)imagePart.size.width() >> (char)imagePart.size.height();
}

void PropertyImagePart::deserialize(CString& data)
{
	uint16_t x = 0, y = 0;
	uint8_t width = 0, height = 0;

	x = data.readGUShort();
	y = data.readGUShort();
	width = data.readGUChar();
	height = data.readGUChar();

	imagePart.position = {std::clamp(x, 0_ui16, 16000_ui16), std::clamp(y, 0_ui16, 16000_ui16)};
	imagePart.size = {std::clamp(width, 0_ui8, 220_ui8), std::clamp(height, 0_ui8, 220_ui8)};
}

void PropertyImagePart::apply(const GameValue& gameValue)
{
	const auto array = gameValue.get<std::vector<double>>();
	if (!array.has_value() || array.value().get().size() < 4)
		return;

	auto& values = array.value().get();
	imagePart.position = {static_cast<uint16_t>(values[0]), static_cast<uint16_t>(values[1])};
	imagePart.size = {static_cast<uint8_t>(values[2]), static_cast<uint8_t>(values[3])};
}

void PropertyImagePart::sanitize()
{
}

std::format_context::iterator PropertyImagePart::format(std::format_context& ctx) const
{
	return std::format_to(ctx.out(), "pos: ({}, {}), size: ({}, {})", imagePart.position.x(), imagePart.position.y(), imagePart.size.width(), imagePart.size.height());
}

// -----------------------------------------------
// PropertySprite

PropertySprite::PropertySprite(uint8_t sprite)
{
	this->sprite = sprite >> 2;
	this->direction = sprite & 0b0000'0011;
}

CString PropertySprite::serialize() const
{
	return CString() >> (char)((sprite << 2) | direction);
}

void PropertySprite::deserialize(CString& data)
{
	uint8_t spriteDir = 0;
	data.readGInto(spriteDir);

	// The first 6 bits are the sprite, the last 2 bits are the direction.
	sprite = spriteDir >> 2;
	direction = spriteDir & 0b0000'0011;
}

void PropertySprite::apply(const GameValue& gameValue)
{
	const auto value = static_cast<uint8_t>(gameValue.getCopy<double>().value_or(0.0));
	sprite = value >> 2;
	direction = value & 0b0000'0011;
}

void PropertySprite::sanitize()
{
}

std::format_context::iterator PropertySprite::format(std::format_context& ctx) const
{
	return std::format_to(ctx.out(), "sprite: {}, direction: {}", sprite, direction);
}

////////////////////////////////////////////////////////////////////////////////

uint8_t Limits::applyMaxHitpoints(const uint8_t maxHitpoints)
{
	const auto server = BabyDI::Get<Server>();
	const auto heartLimit = std::min(server->cached.maxHeartLimit.getValue(), 20_ui8);
	return std::clamp(maxHitpoints, 0_ui8, heartLimit);
}

int8_t Limits::applySwordPower(const int8_t swordPower)
{
	const auto server = BabyDI::Get<Server>();
	const int8_t minimum = (server->cached.enableHealingSwords.getValue() ? static_cast<int8_t>(-server->cached.swordPowerLimit.getValue()) : 0_i8);
	const int8_t maximum = server->cached.swordPowerLimit.getValue();
	return std::clamp(swordPower, minimum, maximum);
}

uint8_t Limits::applyShieldPower(const uint8_t shieldPower)
{
	const auto server = BabyDI::Get<Server>();
	return std::clamp(shieldPower, 0_ui8, server->cached.shieldPowerLimit.getValue());
}

std::string_view Limits::defaultImageExtension()
{
	const auto server = BabyDI::Get<Server>();
	return server->Generation == ServerGeneration::CLASSIC ? "gif"sv : "png"sv;
}

////////////////////////////////////////////////////////////////////////////////

void collectPacketsFromResults(const PropertySendResults& results, CString& outAll, CString& outLevel, CString& outSource, const PropertyContainerGetter& getProp)
{
	// The map allows us to to sort the results by increasing ID order.  If the client receives a prop it doesn't understand, it stops processing them.
	// This ensures that all the props the client CAN read come before the ones it can't.
	// Using a map also allows us to avoid duplicates, as the key is the prop ID.
	static std::map<uint8_t, std::tuple<SetResults, std::shared_ptr<PropertyBase>>, std::less<>> sendOrder;

	// Add all the results to the send order.
	sendOrder.clear();
	for (const auto& [result, prop] : results)
	{
		if (result.resultFlags.test(SetResults::wasInvalid))
			continue;

		sendOrder[result.propId] = std::make_tuple(result, prop);
		for (const auto& additionalPropId : result.resultPropIds)
			sendOrder[additionalPropId] = std::make_tuple(result, nullptr);
	}

	// Loop through all the sorted results and add them to the buffers.
	for (auto& [propId, resultTuple] : sendOrder)
	{
		auto& setResults = std::get<0>(resultTuple);
		std::shared_ptr<PropertyBase> base = std::get<1>(resultTuple);
		if (base == nullptr && !getProp)
			continue;

		// We want to support sending different props for different destinations.
		// As long as we have destinations to send to, we will keep sending the prop.  By default, it will send to every destination.
		// If we have SetResults::getLatestOnSend set, then the callback will return which destinations the prop is for.
		// We can then mark those destinations off and keep looping.

		auto& destinationFlags = setResults.resultFlags;
		SetResults::ResultFlagType sendFlags{setResults.resultFlags};
		size_t loopCount = 0;
		while (destinationFlags.test(SetResults::sendToAll) || destinationFlags.test(SetResults::sendToLevel) || destinationFlags.test(SetResults::sendToSource))
		{
			// If the base prop is null, or if we need to get the latest value on send, execute the callback to get the latest prop value.
			if (base == nullptr || setResults.resultFlags.test(SetResults::getLatestOnSend))
			{
				sendFlags = destinationFlags;
				base = getProp(propId, sendFlags);
			}

			// Send to each destination and mark that it got sent.
			if (sendFlags.test(SetResults::sendToAll))
			{
				outAll >> (char)propId << base->serialize();
				destinationFlags.reset(SetResults::sendToAll);
			}
			if (sendFlags.test(SetResults::sendToLevel))
			{
				outLevel >> (char)propId << base->serialize();
				destinationFlags.reset(SetResults::sendToLevel);
			}
			if (sendFlags.test(SetResults::sendToSource))
			{
				outSource >> (char)propId << base->serialize();
				destinationFlags.reset(SetResults::sendToSource);
			}

			// Sanity check to prevent infinite loops.  If we loop more times than there are possible destinations, something went wrong.
			if (++loopCount > setResults.resultFlags.size())
				break;
		}
	}
}

////////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal::props
