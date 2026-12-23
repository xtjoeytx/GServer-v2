#include <algorithm>
#include <cassert>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <format>
#include <functional>
#include <memory>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include <BabyDI.h>
#include <CString.h>
#include <IEnums.h>

#include <Server.h>
#include <filesystem/File.h>
#include <filesystem/FileSystemTypes.h>
#include <level/LevelItem.h>
#include <npcserver/NPCServer.h>
#include <object/NPC.h>
#include <object/Player.h>
#include <object/Weapon.h>
#include <scripting/Script.h>
#include <scripting/ScriptClass.h>
#include <scripting/ScriptContainers.h>
#include <scripting/ScriptTypes.h>
#include <utilities/CommonTypes.h>
#include <utilities/Log.h>
#include <utilities/StringUtils.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

Weapon::Weapon(const LevelItemType itemType)
	: name(LevelItem::getItemName(itemType)), modTime(clock::now()), m_weaponDefault(itemType)
{
	m_server = BabyDI::Get<Server>();
	assert(m_server != nullptr);
}

Weapon::Weapon(const std::string_view name, const std::string_view image, const std::string_view script)
	: name(name), modTime(clock::now()), m_weaponDefault(LevelItemType::INVALID)
{
	m_server = BabyDI::Get<Server>();
	assert(m_server != nullptr);
	updateWeapon(image, script);
}

//----------------------------

std::shared_ptr<Weapon> Weapon::loadWeapon(const std::filesystem::path& fileName)
{
	// Calculated file name.
	// Non-alphanumeric characters are encoded as %000.

	const auto server = BabyDI::Get<Server>();
	const auto file = server->getFileSystemServer().openi(fs::FileCategory::WEAPON, fileName.string());
	if (file == nullptr || !file->opened())
		return nullptr;

	if (const auto header = file->readLine(); header != "GRAWP001")
		return nullptr;

	const auto weaponName = file->readConfigLine("REALNAME", " "sv);
	auto weaponImage = file->readConfigLine("IMAGE", " "sv);
	const auto bytecodeFile = file->readConfigLine("BYTECODE", " "sv);
	const auto weaponScript = file->readConfigSection("SCRIPT", "SCRIPTEND");
	file->close();

	// Valid Weapon Name?
	if (!weaponName.has_value() || weaponName->empty())
		return nullptr;

	// Fix weapon image.
	if (weaponImage == "-"sv)
		weaponImage.reset();

	// Create the weapon.
	auto weapon = std::make_shared<Weapon>(weaponName.value(), weaponImage.value_or(""s), weaponScript.value_or(""s));
	if (bytecodeFile.has_value() && server->hasNPCServer())
	{
		auto bfile = server->getFileSystemServer().openi(fs::FileCategory::FILE, bytecodeFile.value_or(""s));
		if (auto gs2 = server->getNPCServer()->gs2.lock(); gs2 != nullptr && bfile != nullptr && bfile->opened())
		{
			weapon->m_bytecodeFile = bfile->filePath();

			ScriptExecutionContext scriptContext{.engine = gs2.get()};
			std::vector<uint8_t> bytecode = bfile->readRaw();

			// Strip the header from the bytecode.
			if (bytecode.size() > 8)
			{
				if (std::string_view bytecodeType{reinterpret_cast<const char*>(bytecode.data()) + 2, 6}; bytecodeType == "weapon")
				{
					// Erase the header.
					bfile->setStreamPosition(0);
					const auto length = bfile->readPackedIntegral<2>();
					if (bytecode.size() - 2 >= length)
						bytecode.erase(bytecode.begin(), bytecode.begin() + length + 2);
					else
						bytecode.clear();
				}
			}

			// Wrap the bytecode.
			auto wrapper = std::make_any<std::vector<uint8_t>>(std::move(bytecode));
			scriptContext.script = std::make_shared<std::any>(std::move(wrapper));
			weapon->m_script.setClientCompiledScript(std::make_shared<ScriptExecutionContext>(std::move(scriptContext)));

			// Generate the header.
			weapon->generateScriptHeader();
		}
	}

	// Check for script limits.
	if (const auto& script = weapon->getScript(); script.getClientSideByteCode().empty() && script.getClientSideSource().length() > 0x705F)
		log::printLine(log::server, "WARNING: Clientside script of weapon ({}) exceeds the limit of 28767 bytes.", *weaponName);

	// Set the mod time to the file mod time.
	weapon->modTime = fs::getFileModTime(file->filePath());

	// Check if we need to rename the file.
	const auto expectedFileName = fs::getHTMLEscapedFileName(std::format("weapon{}.txt", weapon->name)).string();
	const auto currentFileName = fs::getANSIFileName(fileName);
	if (expectedFileName != currentFileName)
	{
		if (const auto fileData = server->getFileSystemServer().infoi(fs::FileCategory::WEAPON, currentFileName); fileData != nullptr)
		{
			auto indent = log::server.indent();
			if (server->getFileSystemServer().rename(*fileData, expectedFileName))
				log::printLine(log::server, "Renamed weapon file [{}] to [{}]", currentFileName, expectedFileName);
			else
				log::printLine(log::server, "** Failed to rename weapon file [{}] to [{}]", currentFileName, expectedFileName);
		}
	}

	return weapon;
}

//----------------------------

bool Weapon::saveWeapon()
{
	// Don't save default weapons / empty weapons
	if (this->isDefault() || name.empty())
		return false;

	// If the bytecode filename is set, the weapon is treated as read-only so it can't be saved
	//if (!m_bytecodeFile.empty())
	//	return false;

	const auto fileName = fs::getHTMLEscapedFileName(std::format("weapon{}.txt", name));
	const auto file = m_server->getFileSystemServer().openiForWriting(fs::FileCategory::WEAPON, fileName, true);
	if (!file)
		return false;

	// Write the file.
	file->clear();
	file->writeLine("GRAWP001");
	file->writeConfigLine("REALNAME"sv, name);
	file->writeConfigLine("IMAGE"sv, image);
	if (!m_bytecodeFile.empty())
		file->writeConfigLine("BYTECODE"sv, m_bytecodeFile.filename().string());

	// Write the script.
	const auto& originalSource = m_script.getOriginalSource();
	if (!originalSource.empty())
		file->writeConfigSection("SCRIPT", originalSource, "SCRIPTEND");

	file->close();

	// Record our own save so the file watcher does not reload and compile it again.
	modTime = toSystemClock(file->modifiedTime());
	auto& fileSystem = m_server->getFileSystemServer();
	if (const auto info = fileSystem.infoi(fs::FileCategory::WEAPON, file->filePath().filename()); info != nullptr)
		info->refreshModTime();
	else
		fileSystem.addExisting(fs::FileCategory::WEAPON, file->filePath());

	generateScriptHeader();

	// Queue the created event.
	scripting.events.addEvent(ScriptEventType::CREATED, source::FromServer());

	return true;
}

Weapon& Weapon::updateWeapon(const std::string_view newImage, const std::string_view newScript)
{
	setJoinedClasses("");
	m_script = Script{name, ScriptType::WEAPON, newScript};
	image = newImage;
	modTime = clock::now();

	generateScriptHeader();

	// Queue the created event.
	scripting.events.addEvent(ScriptEventType::CREATED, source::FromServer());

	return *this;
}

//----------------------------

void Weapon::registerWeaponWithPlayer(const std::shared_ptr<Player>& player) const
{
	if (isDefault())
	{
		player->sendPacket(CString() >> (char)PLO_DEFAULTWEAPON >> (char)m_weaponDefault);
		return;
	}

	CString weaponPacket;
	weaponPacket >> (char)PLO_NPCWEAPONADD >> (char)name.length() << name >> (char)NPCProp::IMAGE >> (char)image.length() << image;

	// Classic weapons.
	if (m_script.getClientSideByteCode().empty() && player->getVersion() <= CLVER_5_07)
	{
		const std::string script = getClientSideScript();
		weaponPacket >> (char)NPCProp::SCRIPT >> (short)script.length() << script;
		player->sendPacket(weaponPacket);
	}
	// If we have bytecode, send the weapon headers.
	else if (m_server->Generation == ServerGeneration::MODERN)
	{
		if (const auto classes = getJoinedClassesList(); !classes.empty())
			weaponPacket >> (char)NPCProp::CLASS >> (short)classes.length() << classes;

		// Send the weapon.
		player->sendPacket(weaponPacket);

		// Tell the client the load the script.
		if (!m_headerWithCRC.empty())
		{
			if (player->getVersion() >= CLVER_5_07)
				player->sendPacket(CString() >> (char)PLO_LOADSCRIPT << m_headerWithCRC);
			else if (player->getVersion() >= CLVER_4_042)
				player->sendPacket(CString() >> (char)PLO_WEAPONHASH >> (long long)m_plainChecksum << name);
			else sendByteCodeToPlayer(player);
		}
	}
}

void Weapon::sendByteCodeToPlayer(const std::shared_ptr<Player>& player) const
{
	// Send the bytecode.
	if (const auto& bytecode = m_script.getClientSideByteCode(); !bytecode.empty())
	{
		const auto bytecodePtr = reinterpret_cast<const char*>(bytecode.data());
		const std::string_view bytecodeView(bytecodePtr, bytecode.size());

		if (player->getVersion() >= CLVER_5_07)
			player->sendRawPacket(CString() >> (char)PLO_HEADEREDBYTECODE >> (short)m_header.length() << m_header << bytecodeView);
		else player->sendRawPacket(CString() >> (char)PLO_WEAPONBYTECODE >> (char)name.length() << name << bytecodeView);
	}
}

//----------------------------

std::string Weapon::getJoinedClassesList() const
{
	bool hasExpired = false;
	std::string result;
	for (const auto& classPtr : m_joinedClasses | std::views::values)
	{
		if (auto scriptClass = classPtr.lock(); scriptClass != nullptr)
		{
			result += scriptClass->name;
			result += ',';
		}
		else hasExpired = true;
	}
	if (!result.empty())
		result.pop_back();

	// If we have expired, clear them out.
	if (hasExpired)
	{
		std::erase_if(m_joinedClasses, [](const decltype(m_joinedClasses)::value_type& pair)
		{
			return pair.second.expired();
		});
	}

	return result;
}

void Weapon::setJoinedClasses(std::string_view classes)
{
	if (!m_server->hasNPCServer()) return;

	for (const auto& [handle, classPtr] : m_joinedClasses)
	{
		if (auto scriptClass = classPtr.lock(); scriptClass != nullptr)
			scriptClass->onScriptModified.unsubscribe(handle);
	}

	m_joinedClasses.clear();

	while (!classes.empty())
	{
		auto className = string::extractLine(classes, ',');
		if (className.empty())
			continue;

		className = string::trim(className);
		if (const auto scriptClass = m_server->getNPCServer()->getClass(className); scriptClass != nullptr)
		{
			auto handle = scriptClass->onScriptModified.subscribe(std::bind(&Weapon::updateScriptClass, this, std::placeholders::_1));
			m_joinedClasses.emplace_back(handle, scriptClass);
			m_server->updateWeaponForPlayers(this);
		}
	}
}

void Weapon::joinClass(const std::string_view className)
{
	const auto it = std::ranges::find_if(m_joinedClasses, [&className](const decltype(m_joinedClasses)::value_type& kvp)
	{
		return kvp.second.lock()->name == className;
	});
	if (it != m_joinedClasses.end())
		return;

	if (!m_server->hasNPCServer())
		return;

	if (const auto scriptClass = m_server->getNPCServer()->getClass(className); scriptClass != nullptr)
	{
		auto handle = scriptClass->onScriptModified.subscribe(std::bind(&Weapon::updateScriptClass, this, std::placeholders::_1));
		m_joinedClasses.emplace_back(handle, scriptClass);
		m_server->updateWeaponForPlayers(this);
	}
	else
	{
		log::printLine(log::npc, "Error: Weapon '{}' tried to join class '{}', but it does not exist.", name, className);
	}
}

void Weapon::leaveClass(const std::string_view className)
{
	const auto it = std::ranges::find_if(m_joinedClasses, [&className](const decltype(m_joinedClasses)::value_type& kvp)
	{
		return kvp.second.lock()->name == className;
	});
	if (it == m_joinedClasses.end())
		return;

	if (!m_server->hasNPCServer())
		return;

	if (const auto scriptClass = it->second.lock(); scriptClass != nullptr)
		scriptClass->onScriptModified.unsubscribe(it->first);

	m_joinedClasses.erase(it);
	m_server->updateWeaponForPlayers(this);
}

std::string Weapon::getClientSideScript() const
{
	std::string result{m_script.getClientSideSource()};
	for (const auto& classPtr : m_joinedClasses | std::views::values)
	{
		if (auto scriptClass = classPtr.lock(); scriptClass != nullptr)
		{
			if (const auto& clientSide = scriptClass->getScript().getClientSideSource(); !clientSide.empty())
			{
				result += '\xa7';
				result += clientSide;
			}
		}
	}
	return result;
}

void Weapon::generateScriptHeader()
{
	if (const auto& bytecode = m_script.getClientSideByteCode(); bytecode.empty())
		return;

	std::string desKey;
	m_script.calculateClientByteCodeChecksums(desKey, m_plainChecksum, m_encryptedChecksum);

	// Create the header.
	// [GBYTE2 length_header_and_bytecode]
	// [STRING type,name,[0/1 save_to_disk],[GBYTE[10] desKey]]
	std::vector<std::string> headerParts =
	{
		"weapon",
		name,
		"1",
		desKey
	};
	m_header = string::toCSV(headerParts);

	// Header with CRC32.
	const CString crc32 = CString() >> (long long)m_encryptedChecksum;
	headerParts.push_back(crc32.toString());
	m_headerWithCRC = string::toCSV(headerParts);
}

void Weapon::updateScriptClass(ScriptClass* scriptClass) const
{
	m_server->updateWeaponForPlayers(this);
}

//----------------------------

void Weapon::executeEvents(ScriptEventQueue& events, const ScriptObject& source) const
{
	if (events.queue().empty())
		return;

	m_script.executeEvents(events, source);

	for (auto& scriptClassPtr : m_joinedClasses | std::views::values)
	{
		if (auto scriptClass = scriptClassPtr.lock(); scriptClass != nullptr)
			scriptClass->getScript().executeEvents(events, source);
	}

	events.queue().clear();
}

//----------------------------

ScriptObject source::FromWeapon(const WeaponPtr& weapon)
{
	size_t hash = string::string_hash{}(weapon->name);
	return std::make_pair(hash, ScriptObjectType::WEAPON);
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal
