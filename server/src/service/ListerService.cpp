#include <string_view>

#include <BabyDI.h>
#include <Server.h>
#include <service/ListerService.h>
#include <utilities/CommonTypes.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal::service
{
///////////////////////////////////////////////////////////////////////////////

std::generator<std::string_view> ListerService::getHandledRequestTypes() const noexcept
{
	co_yield "lister"sv;
}

void ListerService::processRequestText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option)
{
	const auto server = BabyDI::Get<Server>();
	auto& list = server->getServerList();

	PlayerID playerId = 0;
	if (source.second == ScriptObjectType::PLAYER)
		playerId = source.first;

	if (option == "simplelist"sv)
	{
		// caller,lister,simplelist
		const auto output = string::toCSVFromPack(caller, type, option);
		list.sendPacket(CString() >> (char)SVO_REQUESTTEXTV2 >> (short)playerId << output);
	}
	else if (option == "subscriptions"sv)
	{
		const std::string output = string::toCSVFromPack(
			std::string{caller},
			std::string{type},
			"subscriptions"s,
			string::toCSVFromPack("unlimited"sv, "Unlimited Subscription"sv, ""sv)
		);

		// TODO: Some versions of the loginserver scripts expected the response of subscriptions2 rather than subscriptions
		server->getServiceManager().sendResponseToSource(source, output);
	}
	else if (option == "bantypes"sv)
	{
		// Type,duration (seconds)
		constexpr std::array builtInBanTypes{
			"Event Interruption,259200"sv,
			"Message Code Abuse,259200"sv,
			"General Scamming,604800"sv,
			"Advertising,604800"sv,
			"General Harassment,604800"sv,
			"Racism or Severe Vulgarity,1209600"sv,
			"Sexual Harassment,1209600"sv,
			"Cheating,2592000"sv,
			"Advertising Money Trade,2592000"sv,
			"Ban Evasion,2592000"sv,
			"Speed Hacking,2592000"sv,
			"Bug Abuse,2592000"sv,
			"Multiple Jailings,2592000"sv,
			"Server Destruction,3888000"sv,
			"Leaking Information,3888000"sv,
			"Account Scam,7776000"sv,
			"Account Sharing,315360000"sv,
			"Hacking,315360000"sv,
			"Multiple Bans,315360000"sv,
			"Other Unlimited,315360001"sv,
		};
		static std::string banTypes = string::toCSV(builtInBanTypes);

		const std::string output = string::joinTwo(string::toCSVFromPack(caller, type, std::string_view{option}), banTypes);
		server->getServiceManager().sendResponseToSource(source, output);
	}
	else if (option == "getglobalitems"sv)
	{
		// Properties for a global tradeable gold item.
		constexpr std::array goldItemTestProps{
			"autobill=1"sv,
			"autobillmine=1"sv,
			"bundle=1"sv,
			"creationtime=1212768763"sv,
			"currenttime=1353248504"sv,
			"description=Gives"sv,
			"duration=2629800"sv,
			"flags=subscription"sv,
			"icon=graalicon_big.png"sv,
			"itemid=1"sv,
			"lifetime=1"sv,
			"owner=global"sv,
			"ownertype=server"sv,
			"price=100"sv,
			"quantity=988506"sv,
			"svtatus=available"sv,
			"title=Gold"sv,
			"tradable=1"sv,
			"typeid=62"sv,
			"world=global"sv,
		} ;
		static std::string goldItemTest = string::toCSV(goldItemTestProps);

		if (source.second == ScriptObjectType::PLAYER)
		{
			if (const auto player = server->getPlayer(source.first); player != nullptr)
			{
				// List of all global items.
				std::array items{goldItemTest};

				// The output elements.
				const std::string output = string::toCSVFromPack(
					std::string{caller},
					std::string{type},
					"globalitems"s,
					player->account.name,
					string::toCSV(items)
				);

				server->getServiceManager().sendResponseToSource(source, output);
			}
		}
	}
}

void ListerService::processSendText(const ScriptObject& source, const std::string_view caller, const std::string_view type, const std::string_view option, const std::string_view params)
{
	const auto server = BabyDI::Get<Server>();
	auto& list = server->getServerList();

	PlayerID playerId = 0;
	if (source.second == ScriptObjectType::PLAYER)
		playerId = source.first;

	if (option == "rebornlist"sv)
	{
		const auto output = string::toCSVFromPack(caller, type, option);
		list.sendPacket(CString() >> (char)SVO_REQUESTTEXTV2 >> (short)playerId << output << ',' << params);
	}
	else if (option == "serverinfo"sv)
	{
		// caller,lister,serverinfo,servername
		const auto output = string::toCSVFromPack(caller, type, option);
		list.sendPacket(CString() >> (char)SVO_REQUESTSVRINFO >> (short)playerId << output << ',' << params);
	}
	else if (option == "getprofile"sv)
	{
		// TODO: NPC support
		// caller,lister,getprofile, accountname
		if (!params.empty())
			list.sendPacket(CString() >> (char)SVO_GETPROF >> (short)playerId >> (char)PLI_PROFILEGET << params);
	}
	else if (option == "setprofile")
	{
		// caller,lister,setprofile, accountname,name,age,sex,country,messenger,email,url,hangout,quote
		if (const auto split = string::fromCSV(params); split.size() > 9)
		{
			const std::string_view accountName = split[0];
			const std::string_view name = split[1];
			const std::string_view age = split[2];
			const std::string_view sex = split[3];
			const std::string_view country = split[4];
			const std::string_view messenger = split[5];
			const std::string_view email = split[6];
			const std::string_view url = split[7];
			const std::string_view hangout = split[8];
			const std::string_view quote = split[9];

			// clang-format off
			// Due to a bug in older gservers and serverlists, for compatibility, PLI_PROFILESET is included.
			list.sendPacket(CString() >> (char)SVO_SETPROF >> (char)PLI_PROFILESET
				>> (char)accountName.length() << accountName
				>> (char)name.length() << name
				>> (char)age.length() << age
				>> (char)sex.length() << sex
				>> (char)country.length() << country
				>> (char)messenger.length() << messenger
				>> (char)email.length() << email
				>> (char)url.length() << url
				>> (char)hangout.length() << hangout
				>> (char)quote.length() << quote
			);
			// clang-format on
		}
	}
	else if (source.second == ScriptObjectType::PLAYER)
	{
		const auto player = server->getPlayer(source.first);
		if (player == nullptr)
			return;

		if (!player->isGuest() && (option == "verifybuddies"sv || option == "addbuddy"sv || option == "deletebuddy"sv))
		{
			auto output = string::joinTwo(string::toCSVFromPack(caller, type, option), params);
			//list.sendTextForPlayer(player, output);
		}
		else if (player->isRC())
		{
			// TODO(RC3): Implement for RC3.
			//	banhistory - each comma separated item per line, just text
			//	staffactivity - each comma separated item per line, just text
			//	localbans - each comma separated item per line, just text (each person banned)
			//	ban - read below

			if (option == "getban" && !params.empty())
			{
				// Send param is computer id. Either 0, or the id. It is required though
				player->sendPacket(CString() >> (char)PLO_SERVERTEXT << "GraalEngine,lister,ban," << params << "," << "0");
				//msgPLI_RC_PLAYERBANGET(params[0]);
			}
		}
	}
}

void ListerService::processResponse(const ScriptObject& source, const std::string_view caller, const std::string_view type, std::string_view option, const std::string_view params)
{
	if (const auto server = BabyDI::Get<Server>(); server != nullptr)
	{
		// The server list script expects the type to be "simpleserverlist" rather than "simplelist".
		if (option == "simplelist")
			option = "simpleserverlist"sv;

		server->getServiceManager().sendResponseToSource(source, string::joinTwo(string::toCSVFromPack(caller, type, option), params));
	}
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal::service
