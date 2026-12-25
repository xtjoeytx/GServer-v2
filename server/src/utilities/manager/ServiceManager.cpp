#include <memory>
#include <string>
#include <string_view>

#include <BabyDI.h>
#include <Server.h>
#include <npcserver/NPCServer.h>
#include <scripting/ScriptTypes.h>
#include <service/IService.h>
#include <utilities/manager/ServiceManager.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

void ServiceManager::registerService(const std::shared_ptr<IService>& service)
{
	if (service == nullptr)
		return;

	m_services.insert_or_assign(std::string{service->getName()}, service);

	for (const auto& keyword : service->getHandledRequestTypes())
		m_registeredKeywords.insert_or_assign(std::string{keyword}, service);
}

void ServiceManager::unregisterService(const std::string_view serviceName)
{
	if (const auto it = m_services.find(std::string{serviceName}); it != m_services.end())
	{
		const auto& service = it->second;
		for (const auto& keyword : service->getHandledRequestTypes())
			m_registeredKeywords.erase(std::string{keyword});

		m_services.erase(it);
	}
}

//----------------------------

void ServiceManager::requestText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option)
{
	if (const auto it = m_registeredKeywords.find(std::string{type}); it != m_registeredKeywords.end())
	{
		if (const auto& service = it->second.lock(); service != nullptr)
			service->processRequestText(source, caller, type, option);
	}
}

void ServiceManager::sendText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	if (const auto it = m_registeredKeywords.find(std::string{type}); it != m_registeredKeywords.end())
	{
		if (const auto& service = it->second.lock(); service != nullptr)
			service->processSendText(source, caller, type, option, params);
	}
}

void ServiceManager::receiveText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	if (const auto it = m_registeredKeywords.find(std::string{type}); it != m_registeredKeywords.end())
	{
		if (const auto& service = it->second.lock(); service != nullptr)
			service->processResponse(source, caller, type, option, params);
	}
}

void ServiceManager::sendResponseToSource(const ScriptObject& source, const std::string_view response)
{
	const auto server = BabyDI::Get<Server>();
	if (source.second != ScriptObjectType::PLAYER)
		return;

	const auto player = server->getPlayer(source.first);
	if (player == nullptr)
		return;

	DEBUGPRINT("[OUT] [ReceiveText] {}: {}", string::toCSV(player->account.name), response);

	// Check for the NPC-Server player.
	// TODO: We can remove all of this once the NPC-Server player can receive output packets.
	if (player->getId() == NPCServerPlayerID)
	{
		if (const auto npcServer = server->getNPCServer(); npcServer != nullptr)
		{
			// Extract the caller from the response as that will be the NPCID of the NPC that needs the response.
			std::string_view responseView{response};
			const auto caller = string::extractCSVToken(responseView);
			if (NPCID npcId = 0; string::toNumber(caller, npcId))
			{
				if (const auto npc = npcServer->getNPC(npcId); npc != nullptr)
				{
					// The NPC does not include params[0] in the event, but we keep it in since the script engine currently ignores the first param (it counts it as the name of a custom script event).
					// TODO(Events): Fix this up when the event system is refactored to use string event names instead of enum values.
					if (auto params = string::fromCSV(response); params.size() > 0)
						npc->scripting.events.addEvent(ScriptEventType::RECEIVETEXT, source::FromServer(), params);
				}
			}
		}
	}
	else
	{
		player->sendPacket(CString() >> (char)PLO_SERVERTEXT << response);
	}
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal
