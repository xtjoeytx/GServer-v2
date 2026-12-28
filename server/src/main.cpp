#include <atomic>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <filesystem>
#include <format>
#include <iostream>
#include <string_view>
#include <string>
#include <vector>
#include <version>

#if __cpp_lib_stacktrace
	#include <exception>
	#include <stacktrace>
#endif

#include <CSocket.h>

#include <BabyDI.h>
#include <CString.h>
#include <IConfig.h>
#include <IUtil.h>

#include <main.h>
#include <Account.h>
#include <Server.h>
#include <utilities/Log.h>
#include <utilities/manager/GuildManager.h>
#include <utilities/manager/ITranslationManager.h>

using namespace preagonal;

// Linux specific stuff.
#if !(defined(_WIN32) || defined(_WIN64))
	#include <unistd.h>
	#ifndef SIGBREAK
		#define SIGBREAK SIGQUIT
	#endif
	#ifdef __APPLE__
		#include <mach-o/dyld.h>
	#endif
#endif

// Function pointer for signal handling.
typedef void (*sighandler_t)(int);

#if __cpp_lib_stacktrace
static void printStackTrace()
{
	try
	{
		if (const auto ex = std::current_exception())
			std::rethrow_exception(ex);
	}
	catch (const std::exception& ex)
	{
		log::printRawLine(log::server, "** [Error] Unhandled exception occurred: {}", ex.what());
	}
	catch (...)
	{
		log::printRawLine(log::server, "** [Error] Unhandled exception occurred: unknown");
	}

	log::printRawLine(log::server, "** Stacktrace:\n{}", std::to_string(std::stacktrace::current()));
}
#endif

// Home path of the gserver.
static CString getBasePath()
{
	CString homePath;
#if defined(_WIN32) || defined(_WIN64)
	// Get the path.
	char path[MAX_PATH];
	DWORD length = GetModuleFileNameA(NULL, path, MAX_PATH);
	std::string_view path_view{ path, length };
	if (auto pos = path_view.find_last_of("\\"); pos != std::string_view::npos)
		path_view = path_view.substr(0, pos);
	homePath = path_view;
#elif __APPLE__
	char path[1024];
	uint32_t size = sizeof(path);
	if (_NSGetExecutablePath(&path[0], &size) == 0)
	{
		// Resolve symlinks and strip off the executable name.
		std::error_code ec;
		auto executable = std::filesystem::canonical(path, ec);
		if (ec) executable = path;

		const std::string directory = executable.parent_path().string();
		homePath = std::string_view{ directory };
	}
	else
		printf("Error getting executable path\n");
#else
	// Get the path to the program.
	char path[1024];
	memset((void*)path, 0, 1024);
	readlink("/proc/self/exe", path, sizeof(path));

	// Assign the path to homepath.
	char* end = strrchr(path, '/');
	if (end != nullptr)
	{
		*end = '\0';
		homePath = path;
	}
#endif
	printf("Calculated home path: %s\n", homePath.text());
	return homePath;
}
std::filesystem::path getBaseHomePath()
{
	static std::filesystem::path homePath{ getBasePath().toString() };
	return homePath;
}

namespace
{
CString overrideServer;
CString overridePort;
CString overrideServerIp;
CString overrideLocalIp;
CString overrideServerInterface;
CString overrideName;
CString overrideStaff;
}

std::atomic_bool shutdownProgram{false};

#ifndef NOMAIN
int main(const int argc, char* argv[])
{
	if (parseArgs(argc, argv))
		return 1;

	{
		// Shut down the server if we get a kill signal.
		signal(SIGINT, (sighandler_t)shutdownServer);
		signal(SIGTERM, (sighandler_t)shutdownServer);
		signal(SIGBREAK, (sighandler_t)shutdownServer);
		signal(SIGABRT, (sighandler_t)shutdownServer);

#if __cpp_lib_stacktrace
		// Set the terminate handler to print the stack trace on unhandled exceptions.
		std::set_terminate(printStackTrace);
#endif

		// Seed the random number generator with the current time.
		srand(static_cast<unsigned int>(time(nullptr)));

		// Load Server Settings
		std::string discovery_mode;
		std::cout << "Determining the server to start... ";
		std::filesystem::path cwd = std::filesystem::current_path();

		auto found_server = [&discovery_mode](const std::string& why, std::string_view server, std::filesystem::path& working_directory, const std::filesystem::path& test_directory)
		{
			if (!working_directory.empty() && !test_directory.empty())
			{
				// Sanity check.
				if (!std::filesystem::exists(working_directory / test_directory))
				{
					std::cout << "FAILED! " << why << " (" << server << ")" << std::endl;
					std::cerr << "Failed to start server: working directory does not exist." << std::endl;
					return false;
				}
				std::filesystem::current_path(working_directory / test_directory);
				working_directory = std::filesystem::current_path();
			}

			std::cout << "success! " << why << std::endl;
			discovery_mode = why;
			overrideServer = server;
			return true;
		};

		// Environment variable / command line (do similar to startupserver.txt)
		if (!overrideServer.isEmpty())
		{
			const bool use_env = getenv("USE_ENV");
			if (!found_server(use_env ? "(environment variable)" : "(command line)", overrideServer.toStringView(), cwd, cwd / "servers" / overrideServer.text()))
				return ERR_SETTINGS;
		}

		// Current working directory.
		if (overrideServer.isEmpty())
		{
			if (std::filesystem::exists(cwd / "config" / "serveroptions.txt") && !found_server("(current working directory)", cwd.filename().generic_string(), cwd, {}))
				return ERR_SETTINGS;
		}

		// startupserver.txt
		if (overrideServer.isEmpty())
		{
			CString startup;
			startup.load("startupserver.txt");
			startup = startup.readString("\n").replaceAllI("\r", "");

			if (!startup.isEmpty() && !found_server("(startupserver.txt)", startup.text(), cwd, cwd / "servers" / startup.text()))
				return ERR_SETTINGS;
		}

		// Number of directories.
		if (overrideServer.isEmpty())
		{
			std::vector<std::filesystem::path> servers;

			for (const auto& p : std::filesystem::directory_iterator{ "servers" })
			{
				if (p.is_directory())
					servers.push_back(p.path().filename());
			}

			if (servers.size() == 1 && !found_server("(directory search)", servers.front().generic_string(), cwd, cwd / "servers" / servers.front()))
				return ERR_SETTINGS;
		}

		// Failure.
		if (overrideServer.isEmpty() || !std::filesystem::exists(cwd / "config" / "serveroptions.txt"))
		{
			std::cout << "FAILED!" << std::endl;
			std::cerr << "Failed to start server: no server specified and no default server found." << std::endl;
			return ERR_SETTINGS;
		}

		// Create the server.
		auto* server = BabyDI_PROVIDE(Server, new Server(overrideServer));
		[[maybe_unused]] auto* guilds = BabyDI_PROVIDE(GuildManager, new GuildManager());

		// Program announcements.
		log::printLine(log::server, "------------------------------ START ------------------------------");
		log::printLine(log::server, "{} {} version {}", APP_VENDOR, APP_NAME, APP_VERSION);
		log::printLine(log::server, "Programmed by {}.", APP_CREDITS);
		log::printLine(log::server, "");

		// Initialize the server.
		log::printLine(log::server, "Starting server: {}.", overrideServer);
		{
			auto indent = log::server.indent();
			log::printLine(log::server, "{}: {}", discovery_mode, std::filesystem::current_path().generic_string());
		}
		if (server->init(overrideServerIp, overridePort, overrideLocalIp, overrideServerInterface) != 0)
		{
			log::printLine(log::server, "** [Error] Failed to start server: {}", overrideServer);
			return 1;
		}

		// Save override settings.
		{
			auto& settings = server->getSettings();

			if (!overrideStaff.isEmpty())
			{
				if (!server->isStaff(overrideStaff))
				{
					auto staff = settings.get<std::string>("staff").value_or("");
					settings.set("staff", std::format("{},{}", staff, overrideStaff.toStringView()));
				}

				Account accfs;
				server->getAccountLoader().loadAccount(overrideStaff.toStringView(), accfs);
				if (accfs.onlineSeconds == 0)
				{
					server->getAccountLoader().loadAccount("YOURACCOUNT", accfs);
					accfs.name = overrideStaff.toStringView();
					server->getAccountLoader().saveAccount(accfs);
				}
			}
		}

		// Announce that the program is now running.
		log::print(log::server, "Started server {}", server->getName());
		if (server->getSettings().exists("name"))
			log::printLine(log::server, " ({})", server->getSettings().get<std::string>("name").value_or(""));
		else
			log::printLine(log::server, "");

	#if defined(WIN32) || defined(WIN64)
		log::printLine(log::server, "Press CTRL+C to close the program.  DO NOT CLICK THE X, you will LOSE data!");
	#endif

		// Run the server.
		(*server)();

		// Destroy the sockets.
		CSocket::socketSystemDestroy();

		BabyDI_RELEASE(Server);
		BabyDI_RELEASE(GuildManager);
		BabyDI_RELEASE(ITranslationManager);
	}

	return ERR_SUCCESS;
}
#endif
/*
	Extra-Cool Functions :D
*/

void shutdownServer(int signal)
{
	log::printLine(log::server, "The server is now shutting down...");
	shutdownProgram = true;
}

bool parseArgs(const int argc, char* argv[])
{
	std::vector<CString> args;

	auto test_for_end = [&args](auto&& iterator, auto&& end)
	{
		if (iterator == end)
		{
			printHelp(args[0].text());
			return true;
		}
		return false;
	};

	bool use_env = getenv("USE_ENV");

	if (!use_env)
	{
		for (int i = 0; i < argc; ++i)
			args.emplace_back(argv[i]);

		for (auto i = args.begin(); i != args.end(); ++i)
		{
			if (i->find("--") == 0)
			{
				CString key(i->subString(2));
				if (key == "help")
				{
					printHelp(args[0].text());
					return true;
				}
				else
				{
					if (test_for_end(++i, args.end()))
						return true;

					if (key == "server")
						overrideServer = *i;
					else if (key == "port" && overrideServer.isEmpty())
						overridePort = *i;
					else if (key == "localip" && overrideServer.isEmpty())
						overrideLocalIp = *i;
					else if (key == "serverip" && overrideServer.isEmpty())
						overrideServerIp = *i;
					else if (key == "interface" && overrideServer.isEmpty())
						overrideServerInterface = *i;
					else if (key == "staff" && overrideServer.isEmpty())
						overrideStaff = *i;
					else if (key == "name" && overrideServer.isEmpty())
						overrideName = *i;
				}
			}
			else if ((*i)[0] == '-')
			{
				for (int j = 1; j < i->length(); ++j)
				{
					if ((*i)[j] == 'h')
					{
						printHelp(args[0].text());
						return true;
					}
					if ((*i)[j] == 's')
					{
						if (test_for_end(++i, args.end()))
							return true;
						overrideServer = *i;
					}
					if ((*i)[j] == 'p' && !overrideServer.isEmpty())
					{
						if (test_for_end(++i, args.end()))
							return true;
						overridePort = *i;
					}
				}
			}
		}
	}
	else
	{
		if (getenv("SERVER"))
			overrideServer = getenv("SERVER");

		if (getenv("PORT") && overrideServer.isEmpty())
			overridePort = getenv("PORT");

		if (getenv("LOCALIP") && overrideServer.isEmpty())
			overrideLocalIp = getenv("LOCALIP");

		if (getenv("SERVERIP") && overrideServer.isEmpty())
			overrideServerIp = getenv("SERVERIP");

		if (getenv("INTERFACE") && overrideServer.isEmpty())
			overrideServerInterface = getenv("INTERFACE");

		if (getenv("STAFFACCOUNT") && overrideServer.isEmpty())
			overrideStaff = getenv("STAFFACCOUNT");

		if (getenv("SERVERNAME") && overrideServer.isEmpty())
			overrideName = getenv("SERVERNAME");
	}

	return false;
}

void printHelp(const char* pname)
{
	printf("%s %s version %s\n", APP_VENDOR, APP_NAME, APP_VERSION);
	printf("Programmed by %s.\n\n", APP_CREDITS);
	printf("USAGE: %s [options]\n\n", pname);
	printf("Commands:\n\n");
	printf(" -h, --help\t\tPrints out this help text.\n");
	printf(" -s, --server DIR\tOverride the servers.txt by specifying which server directory to use.\n");
	printf(" -p, --port PORT\tSpecify which port to use when using servers.txt override.\n");
	printf(" --localip IP\tSpecify which IP to retrieve when on the same network as the server.\n");
	printf(" --serverip IP\tSpecify which IP that the listserver should deliver to clients.\n");
	printf(" --interface IP\tSpecify which IP to bind the server to.\n");

	printf("\n");
}
