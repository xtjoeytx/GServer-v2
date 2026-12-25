#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

#include <CString.h>

#include <Server.h>
#include <UpdatePackage.h>
#include <filesystem/FileSystem.h>
#include <filesystem/FileSystemTypes.h>
#include <utilities/Log.h>
#include <utilities/StringUtils.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

std::optional<UpdatePackage> UpdatePackage::load(Server* const server, const std::filesystem::path& name)
{
	// Search for the file in the filesystem.
	const auto& fileSystem = server->getFileSystem();
	if (const auto fileInfo = fileSystem.infoi(fs::FileCategory::FILE, name.filename()); fileInfo != nullptr)
	{
		// Calculate the checksum for the gupd file.
		UpdatePackage updatePackage{.filePath = fileInfo->file};
		updatePackage.reload(server);
		return updatePackage;
	}

	return std::nullopt;
}

void UpdatePackage::reload(Server* const server)
{
	const auto& fileSystem = server->getFileSystem();
	const auto fileInfo = fileSystem.infoi(fs::FileCategory::FILE, filePath.filename());
	if (fileInfo == nullptr)
		return;

	// Info from the file.
	checksum = fileInfo->calculateCRC32();
	sizeOfAllFiles = fileInfo->fileSize;

	// Clear lists.
	fileList.clear();
	flags.clear();
	subpackages.clear();

	// Load the contents.
	const auto fileData = fileInfo->openFile();
	if (fileData == nullptr)
		return;

	// Check for a valid header.
	if (const auto header = fileData->readLine(); header != "GRPKG001")
		return;

	// Read the file.
	std::string curLine;
	while (!fileData->finishedReading())
	{
		// Read the line.
		fileData->readLine(curLine);
		std::string_view line{string::trim(curLine)};
		if (line.empty())
			continue;

		// Get the line data.
		// ReSharper disable once CppTooWideScopeInitStatement
		const auto [section, data] = string::extractConfigParts(line);

		// Process the section.
		if (section == "NAME")
		{
			name = data;
		}
		else if (section == "DESCRIPTION")
		{
			description = string::join(fileData->readLinesUntilSectionEnd("DESCRIPTIONEND"sv), "\n");
		}
		else if (section == "MODE")
		{
			mode = data;
		}
		else if (section == "VERSION")
		{
			version = data;
		}
		else if (section == "PLATFORM")
		{
			platform = data;
		}
		else if (section == "USECHECKSUM")
		{
			useChecksum = string::equalsi(data, "true"sv);
		}
		else if (section == "PROTECTOVERWRITE")
		{
			protectOverwrite = string::equalsi(data, "true"sv);
		}
		else if (section == "FLAG")
		{
			flags.emplace_back(data);
		}
		else if (section == "SUBPACKAGE")
		{
			subpackages.emplace_back(data);
		}
		else if (section == "FILE")
		{
			// File was not found in the filesystem
			std::filesystem::path dataPath{data};
			const auto packagedFile = fileSystem.infoi(fs::FileCategory::FILE, dataPath.filename());
			if (packagedFile == nullptr)
			{
				server->sendToRC(CString() << "[Server]: Unable to find file '" << data << "' in package '" << filePath.filename().string() << "'");
			}
			else
			{
				fileList.try_emplace(packagedFile->file.filename().string(), FileEntry{.size = packagedFile->fileSize, .checksum = packagedFile->calculateCRC32()});
				sizeOfAllFiles += packagedFile->fileSize;
			}
		}
		else
		{
			log::printLine(log::server, "[WARNING] Unknown section '{}' in update package '{}'", section, name);
		}
	}
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal
