#ifndef PACKAGESERVICE_H
#define PACKAGESERVICE_H

#include <string_view>

#include <scripting/ScriptTypes.h>
#include <service/IService.h>
#include <utilities/std/generator.h>

using namespace std::literals;

///////////////////////////////////////////////////////////////////////////////
namespace preagonal::service
{
///////////////////////////////////////////////////////////////////////////////

class PackageService : public IService
{
public:
	~PackageService() override = default;

	/// @brief Gets the name of the service.
	/// @return The name of the service.
	std::string_view getName() const noexcept override;

	/// @brief Gets the registered keywords for the service.
	/// @return A generator of registered keywords.
	std::generator<std::string_view> getHandledRequestTypes() const noexcept override;

	/// @brief Processes a request for a registered keyword.
	/// @param source The source of the request.
	/// @param type The keyword to process.
	/// @param caller The caller of the keyword.
	/// @param option The request for the keyword.
	void processRequestText(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option) override;

	/// @brief Processes a request for a registered keyword.
	/// @param source The source of the request.
	/// @param type The keyword to process.
	/// @param caller The caller of the keyword.
	/// @param option The request for the keyword.
	/// @param params The parameters for the request.
	void processSendText(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option, std::string_view params) override;

	/// @brief Processes a response to a request.
	/// @param source The source of the request who should receive the response.
	/// @param type The keyword to process.
	/// @param caller The caller of the keyword.
	/// @param option The request for the keyword.
	/// @param params The parameters for the request.
	void processResponse(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option, std::string_view params) override;
};

//----------------------------

inline std::string_view PackageService::getName() const noexcept
{
	return "PackageService"sv;
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal::service

#endif // PACKAGESERVICE_H
