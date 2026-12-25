#ifndef SERVICEMANAGER_H
#define SERVICEMANAGER_H

#include <memory>
#include <string_view>

#include <service/IService.h>
#include <utilities/CommonTypes.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

class ServiceManager
{
public:
	ServiceManager() = default;

public:
	void registerService(const std::shared_ptr<IService>& service);
	void unregisterService(std::string_view serviceName);

public:
	/// @brief Sends a request to the service manager, which will forward it to the appropriate service.
	/// @details The caller should be the original source of the request and should not be changed.
	/// @param source The source of the request (e.g., a player or NPC).
	/// @param caller The caller of the request.
	/// @param type The keyword of the request.
	/// @param option The request itself.
	void requestText(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option);

	/// @brief Sends a request to the service manager, which will forward it to the appropriate service.
	/// @details The caller should be the original source of the request and should not be changed.
	/// @param source The source of the request (e.g., a player or NPC).
	/// @param caller The caller of the request.
	/// @param type The keyword of the request.
	/// @param option The request itself.
	/// @param params The parameters for the request.
	void sendText(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option, std::string_view params);

	/// @brief Sends a response to the service manager, which will forward it to the appropriate service.
	/// @param source The source of the request (e.g., a player or NPC).
	/// @param caller The caller of the request.
	/// @param type The keyword of the request.
	/// @param option The request itself.
	/// @param params The parameters for the request.
	void receiveText(const ScriptObject& source, std::string_view caller, std::string_view type, std::string_view option, std::string_view params);

	/// @brief Sends a response to the original source of a request.
	/// @param source The source of the original request.
	/// @param response The response text to send.
	static void sendResponseToSource(const ScriptObject& source, std::string_view response);

protected:
	string_map<std::shared_ptr<IService>> m_services;
	string_map<std::weak_ptr<IService>> m_registeredKeywords;
};

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal

#endif // SERVICEMANAGER_H
