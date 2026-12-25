#ifndef UPDATEPACKAGE_H
#define UPDATEPACKAGE_H

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

class Server;

struct UpdatePackage
{
public:
	struct FileEntry
	{
		uint32_t size;
		uint32_t checksum;
	};

	using FileList = std::unordered_map<std::string, FileEntry>;

public:
	/// Load an UpdatePackage from the filesystem
	/// @param server pointer to the server instance, used to access the filesystem
	/// @param name filename of the package (ex: base_package.gupd)
	/// @return UpdatePackage if it was successfully loaded, otherwise a nullopt
	static std::optional<UpdatePackage> load(Server* const server, const std::filesystem::path& name);

	/// @brief Reload the UpdatePackage from the filesystem
	/// @param server pointer to the server instance, used to access the filesystem
	void reload(Server* const server);

public:
	std::filesystem::path filePath;
	uint32_t checksum = 0;
	uint32_t sizeOfAllFiles = 0;

public:
	std::string name;
	std::string description;
	std::string version;
	std::string platform;
	std::string mode;
	bool useChecksum = false;
	bool protectOverwrite = false;
	FileList fileList;
	std::vector<std::string> flags;
	std::vector<std::string> subpackages;
};

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal

#endif // UPDATEPACKAGE_H
