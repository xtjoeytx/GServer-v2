#ifndef ISERVICE_H
#define ISERVICE_H

#include <string_view>

#include <scripting/ScriptTypes.h>
#include <utilities/std/generator.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

struct IService
{
	virtual ~IService() = default;

	/// @brief Gets the name of the service.
	/// @return The name of the service.
	virtual std::string_view getName() const noexcept = 0;

	/// @brief Gets the request types the service handles.
	/// @return A generator of request types.
	virtual std::generator<std::string_view> getHandledRequestTypes() const noexcept = 0;

	/// @brief Processes a request for a registered keyword.
	/// @param source The source of the request.
	/// @param type The keyword to process.
	/// @param caller The caller of the keyword.
	/// @param option The request for the keyword.
	virtual void processRequestText(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option) = 0;

	/// @brief Processes a request for a registered keyword.
	/// @param source The source of the request.
	/// @param type The keyword to process.
	/// @param caller The caller of the keyword.
	/// @param option The request for the keyword.
	/// @param params The parameters for the request.
	virtual void processSendText(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option, std::string_view params) = 0;

	/// @brief Processes a response to a request.
	/// @param source The source of the request who should receive the response.
	/// @param type The keyword to process.
	/// @param caller The caller of the keyword.
	/// @param option The request for the keyword.
	/// @param params The parameters for the request.
	virtual void processResponse(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option, std::string_view params) = 0;
};

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal

#endif // ISERVICE_H
