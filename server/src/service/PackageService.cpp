#include <string_view>

#include <BabyDI.h>
#include <Server.h>
#include <service/PackageService.h>
#include <utilities/CommonTypes.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal::service
{
///////////////////////////////////////////////////////////////////////////////

std::generator<std::string_view> PackageService::getHandledRequestTypes() const noexcept
{
	co_yield "packageinfo"sv;
}

void PackageService::processRequestText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option)
{
	const auto server = BabyDI::Get<Server>();

	if (const auto updatePackage = server->getPackageManager().findOrAddResource(option))
	{
		const auto packageArgs = string::toCSVFromPack(
			std::string{caller},
			std::string{type},
			std::string{option},
			string::to_string(updatePackage->fileList.size()),
			string::to_string(updatePackage->sizeOfAllFiles)
		);
		server->getServiceManager().sendResponseToSource(source, packageArgs);
	}
}

void PackageService::processSendText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
}

void PackageService::processResponse(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	if (const auto server = BabyDI::Get<Server>(); server != nullptr)
		server->getServiceManager().sendResponseToSource(source, string::joinTwo(string::toCSVFromPack(caller, type, option), params));
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal::service
