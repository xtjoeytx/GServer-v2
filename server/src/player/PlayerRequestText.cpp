#include <vector>

#include <CString.h>
#include <IEnums.h>

#include <Server.h>
#include <network/IPacketHandler.h>
#include <object/Player.h>
#include <player/PlayerProps.h>
#include <utilities/Log.h>
#include <utilities/StringUtils.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal
{
///////////////////////////////////////////////////////////////////////////////

HandlePacketResult Player::msgPLI_REQUESTTEXT(CString& pPacket)
{
	const CString packet = pPacket.readString("");
	DEBUGPRINT("[ IN] [RequestText] from {} -> {}", string::toCSV(account.name), packet);

	const auto split = string::fromCSV(packet.toStringView());
	if (split.size() < 3)
		return HandlePacketResult::Handled;

	const std::string_view caller = split[0];
	const std::string_view keyword = split[1];
	const std::string_view request = split[2];

	m_server->getServiceManager().requestText(source::FromPlayer(m_id), caller, keyword, request);
	return HandlePacketResult::Handled;
}

HandlePacketResult Player::msgPLI_SENDTEXT(CString& pPacket)
{
	const CString packet = pPacket.readString("");
	DEBUGPRINT("[ IN] [SendText] {}: {}", string::toCSV(account.name), packet);

	const auto split = string::fromCSV(packet.toStringView());
	if (split.size() < 3)
		return HandlePacketResult::Handled;

	const std::string_view caller = split[0];
	const std::string_view type = split[1];
	const std::string_view option = split[2];
	const auto params = string::toCSV(split | std::views::drop(3));

	if (type == "lister"sv && inList(option, "getprofile"sv, "setprofile"sv))
	{
		m_usingScriptedProfile = true;
		m_profileCaller = caller;

		// Security check on setprofile to only let the player change their own profile.
		if (option == "setprofile"sv && split.size() > 12)
		{
			if (const auto& accountName = split[3]; string::equalsi(accountName, account.name))
				m_server->getServiceManager().sendText(source::FromPlayer(m_id), caller, type, option, params);

			return HandlePacketResult::Handled;
		}
	}

	m_server->getServiceManager().sendText(source::FromPlayer(m_id), caller, type, option, params);
	return HandlePacketResult::Handled;
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal
