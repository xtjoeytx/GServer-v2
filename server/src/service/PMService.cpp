#include <string_view>

#include <BabyDI.h>
#include <Server.h>
#include <player/PlayerClient.h>
#include <service/PMService.h>
#include <utilities/CommonTypes.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal::service
{
///////////////////////////////////////////////////////////////////////////////

std::generator<std::string_view> PMService::getHandledRequestTypes() const noexcept
{
	co_yield "pmservers"sv;
	co_yield "pmserverplayers"sv;
	co_yield "pmunmapserver"sv;
	co_yield "pmguilds"sv;
	co_yield "pmguildplayers"sv;
	co_yield "pmunmapguild"sv;
}

void PMService::processRequestText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option)
{
	const auto server = BabyDI::Get<Server>();
	auto& list = server->getServerList();

	if (source.second != ScriptObjectType::PLAYER)
		return;

	const auto player = server->getPlayer<PlayerClient>(source.first);
	if (player == nullptr)
		return;

	// pmservers
	// pmguilds

	if (type == "pmserverplayers")
		player->addExternalServer(option);
	else if (type == "pmunmapserver")
		player->removeExternalServer(option);
	// pmguildplayers
	// pmunmapguild

	const auto output = string::toCSVFromPack(caller, type, option);
	list.sendPacket(CString() >> (char)SVO_REQUESTTEXTV2 >> (short)player->getId() << output);
}

void PMService::processSendText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
}

void PMService::processResponse(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	if (const auto server = BabyDI::Get<Server>(); server != nullptr)
	{
		if (source.second == ScriptObjectType::PLAYER)
		{
			const auto player = server->getPlayer(source.first, PLTYPE_ANYPLAYER | PLTYPE_NPCSERVER);
			if (player == nullptr)
				return;

			if (type == "pmserverplayers")
				player->setExternalServerPlayers(option, params);
			//else if (type == "pmguildplayers")
		}

		server->getServiceManager().sendResponseToSource(source, string::joinTwo(string::toCSVFromPack(caller, type, option), params));
	}
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal::service
