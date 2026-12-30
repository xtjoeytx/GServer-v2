#include <string_view>

#include <BabyDI.h>
#include <Server.h>
#include <service/IRCService.h>
#include <utilities/CommonTypes.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal::service
{
///////////////////////////////////////////////////////////////////////////////

std::generator<std::string_view> IRCService::getHandledRequestTypes() const noexcept
{
	co_yield "irc"sv;
}

void IRCService::processRequestText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option)
{
}

void IRCService::processSendText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	if (source.second != ScriptObjectType::PLAYER)
		return;

	const auto server = BabyDI::Get<Server>();
	auto& list = server->getServerList();

	if (option == "join"sv)
	{
		// Works around a client bug where it packs all the channels to join inside a single parameter, then a trailing second parameter.
		std::string_view paramsView{params};
		const auto channel = string::extractCSVToken(paramsView);
		list.sendText(source, caller, type, option, channel);
	}
	else
	{
		list.sendText(source, caller, type, option, params);
	}
}

void IRCService::processResponse(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	const auto server = BabyDI::Get<Server>();
	if (server == nullptr || source.second != ScriptObjectType::PLAYER) return;

	const auto player = server->getPlayer(source.first, PLTYPE_ANYPLAYER | PLTYPE_NPCSERVER);
	if (player == nullptr)
		return;

	if (const auto split = string::fromCSV(params); !split.empty())
	{
		// These responses need to be stripped down before being mirrored to the player.
		if (option == "login"sv || option == "addchanneluser"sv || option == "deletechanneluser"sv)
		{
			if (option == "login"sv && split.size() > 1)
			{
				const std::string_view nickname{split[0]};
				server->getServiceManager().sendResponseToSource(source, string::joinTwo(string::toCSVFromPack(caller, type, option), nickname));

				// The splits are a list of channel name/nickname pairs.
				for (const auto& channelPair : split | std::views::drop(1))
				{
					std::string_view channelPairView{channelPair};
					const auto channel = string::extractCSVToken(channelPairView);
					const auto channelNickname = string::extractCSVToken(channelPairView);
					player->addExternalPlayer(channel, std::format("irc:{}", channel), channelNickname, std::nullopt, std::nullopt, std::nullopt, PlayerListCategory::CHANNELCLOSED);
				}
			}
			else if (option == "addchanneluser"sv && split.size() > 4)
			{
				const std::string_view channel = split[0];
				const std::string_view nickname = split[1];
				const std::string_view servername = split[2];
				const std::string_view sourceaccount = split[3];
				const std::string_view account = split[4];
				server->getServiceManager().sendResponseToSource(source, string::toCSVFromPack(caller, type, option, channel, nickname, servername, sourceaccount));
				player->addChatChannelUser(channel, account, nickname);
			}
			else if (option == "deletechanneluser"sv && split.size() > 2)
			{
				const std::string_view channel = split[0];
				const std::string_view nickname = split[1];
				const std::string_view account = split[2];
				server->getServiceManager().sendResponseToSource(source, string::toCSVFromPack(caller, type, option, channel, nickname));
				player->removeChatChannelUser(channel, account);
			}
		}
		// These can just be mirrored as-is.
		else
		{
			server->getServiceManager().sendResponseToSource(source, string::joinTwo(string::toCSVFromPack(caller, type, option), params));

			if (option == "logout"sv)
			{
				auto& externalPlayers = player->getExternalPlayerList();
				const auto chatChannels = externalPlayers
					| std::views::filter([](const auto& kvp) { return kvp.second != nullptr && kvp.second->getServerName().starts_with("irc:"sv); })
					| std::views::transform([](const auto& kvp) { return kvp.second->getServerName(); })
					| std::ranges::to<std::vector<std::string>>();

				for (const auto& channel : chatChannels)
					player->removeChatChannel(channel);
			}
			else if (option == "join"sv)
			{
				for (const auto& channel : split)
				{
					if (!channel.empty())
						player->addChatChannel(channel);
				}
			}
			else if (option == "part"sv)
			{
				for (const auto& channel : split)
				{
					if (!channel.empty())
						player->removeChatChannel(channel);
				}
			}
			// privmsg
			// notice
		}
	}
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal::service
