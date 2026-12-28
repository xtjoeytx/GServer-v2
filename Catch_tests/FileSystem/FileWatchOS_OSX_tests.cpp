#ifdef PLATFORM_APPLE

#define CATCH_CONFIG_MAIN
#include "catch2/catch_all.hpp"

#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

#include <unistd.h>

#include <filesystem/FileSystemTypes.h>
#include <filesystem/watch/FileWatch.h>

using namespace preagonal::fs;
using namespace std::chrono_literals;

namespace
{

// The order matters, since files are tracked by name.
using Events = std::vector<std::string>;

// Watches a temporary directory and records the events as strings, like "Renamed sub/new.txt <- old.txt".
class WatchedDirectory
{
public:
	WatchedDirectory()
	{
		std::string name = (std::filesystem::temp_directory_path() / "gs2emu_filewatch_XXXXXX").string();
		if (mkdtemp(name.data()) == nullptr)
			throw std::runtime_error("Failed to create a temporary directory.");

		root = name;
		std::filesystem::create_directories(root / "watched" / "sub");
		std::filesystem::create_directories(root / "outside");
	}

	~WatchedDirectory()
	{
		watcher.removeAll();

		std::error_code ec;
		std::filesystem::remove_all(root, ec);
	}

	uint32_t watch(const bool recursive = true, const std::string& name = "watched")
	{
		return watcher.add(root / name, [this](uint32_t, const std::filesystem::path& dir, const std::filesystem::path& file, const std::filesystem::path& oldFile, FileEventCollection e)
		{
			std::string event;
			if (e.test(FileEvent::Invalid)) event += "Invalid ";
			if (e.test(FileEvent::Added)) event += "Added ";
			if (e.test(FileEvent::Deleted)) event += "Deleted ";
			if (e.test(FileEvent::Modified)) event += "Modified ";
			if (e.test(FileEvent::Renamed)) event += "Renamed ";

			event += (dir / file).lexically_relative(root / "watched").string();
			if (!oldFile.empty())
				event += " <- " + oldFile.string();
			events.push_back(event);
		}, recursive);
	}

	// Waits for a number of events, then a little longer to catch any we didn't expect.
	Events collect(const size_t count)
	{
		const auto timeout = std::chrono::steady_clock::now() + 5s;
		while (events.size() < count && std::chrono::steady_clock::now() < timeout)
			pump(10ms);

		const auto settled = std::chrono::steady_clock::now() + 300ms;
		while (std::chrono::steady_clock::now() < settled)
			pump(10ms);

		return std::exchange(events, {});
	}

	// Creates an empty file.  Writing to a new file could also send a modified event, depending on the timing.
	void create(const std::filesystem::path& file) const
	{
		write(file, "");
	}

	void write(const std::filesystem::path& file, const std::string& contents) const
	{
		std::ofstream(root / file) << contents;
	}

	void rename(const std::filesystem::path& from, const std::filesystem::path& to) const
	{
		std::filesystem::rename(root / from, root / to);
	}

	void permissions(const std::filesystem::path& file, const std::filesystem::perms permissions) const
	{
		std::filesystem::permissions(root / file, permissions);
	}

	std::filesystem::path root;
	watch::FileWatch watcher;

private:
	void pump(const std::chrono::milliseconds delay)
	{
		watcher.update();
		std::this_thread::sleep_for(delay);
	}

	Events events;
};

} // namespace

SCENARIO("FileWatch")
{
	GIVEN("A recursively watched directory with a file")
	{
		WatchedDirectory directory;
		directory.write("watched/file.txt", "1");
		REQUIRE(directory.watch() != 0);

		WHEN("nothing changes")
		{
			THEN("the existing file sends no events")
			{
				REQUIRE(directory.collect(0) == Events{});
			}
		}

		WHEN("creating a file")
		{
			directory.create("watched/new.txt");
			THEN("it is added")
			{
				REQUIRE(directory.collect(1) == Events{"Added new.txt"});

				// FSEvents still flags the file as created here.
				AND_WHEN("modifying it")
				{
					directory.write("watched/new.txt", "22");
					THEN("it is modified, not added again")
					{
						REQUIRE(directory.collect(1) == Events{"Modified new.txt"});
					}
				}
			}
		}

		WHEN("deleting the file")
		{
			std::filesystem::remove(directory.root / "watched/file.txt");
			THEN("it is deleted")
			{
				REQUIRE(directory.collect(1) == Events{"Deleted file.txt"});
			}
		}

		WHEN("renaming the file")
		{
			directory.rename("watched/file.txt", "watched/other.txt");
			THEN("it is a single rename")
			{
				REQUIRE(directory.collect(1) == Events{"Renamed other.txt <- file.txt"});
			}
		}

		WHEN("only changing the case of the file name")
		{
			directory.rename("watched/file.txt", "watched/FILE.txt");
			THEN("it is a single rename")
			{
				REQUIRE(directory.collect(1) == Events{"Renamed FILE.txt <- file.txt"});
			}
		}

		WHEN("moving the file to another directory")
		{
			directory.rename("watched/file.txt", "watched/sub/file.txt");
			THEN("it is deleted, then added")
			{
				REQUIRE(directory.collect(2) == Events{"Deleted file.txt", "Added sub/file.txt"});

				AND_WHEN("moving it back to the parent directory")
				{
					directory.rename("watched/sub/file.txt", "watched/file.txt");
					THEN("it is deleted, then added")
					{
						REQUIRE(directory.collect(2) == Events{"Deleted sub/file.txt", "Added file.txt"});
					}
				}
			}
		}

		// The other file can cause the destination to be scanned before we get the events for the move.
		WHEN("repeatedly moving the file while the destination is changing")
		{
			THEN("it is always deleted, then added")
			{
				std::string from = "file.txt";
				std::string to = "sub/file.txt";
				for (int i = 0; i < 28; ++i)
				{
					directory.write(("watched" / std::filesystem::path{to}).replace_filename("other.txt"), std::to_string(i));
					std::this_thread::sleep_for(std::chrono::milliseconds{i / 2});
					directory.rename("watched/" + from, "watched/" + to);

					auto events = directory.collect(3);
					std::erase_if(events, [](const auto& event) { return event.ends_with("other.txt"); });
					REQUIRE(events == Events{"Deleted " + from, "Added " + to});
					std::swap(from, to);
				}
			}
		}

		WHEN("replacing the file with one from outside the directory")
		{
			directory.write("outside/file.txt", "22");
			directory.rename("outside/file.txt", "watched/file.txt");
			THEN("it is modified")
			{
				REQUIRE(directory.collect(1) == Events{"Modified file.txt"});
			}
		}

		WHEN("moving a directory in")
		{
			std::filesystem::create_directories(directory.root / "outside/moved/deep");
			directory.write("outside/moved/a.txt", "1");
			directory.write("outside/moved/deep/b.txt", "1");
			directory.rename("outside/moved", "watched/moved");
			THEN("the files inside are added")
			{
				REQUIRE(directory.collect(2) == Events{"Added moved/a.txt", "Added moved/deep/b.txt"});

				AND_WHEN("moving it back out")
				{
					directory.rename("watched/moved", "outside/moved");
					THEN("the files inside are deleted")
					{
						REQUIRE(directory.collect(2) == Events{"Deleted moved/a.txt", "Deleted moved/deep/b.txt"});
					}
				}
			}
		}

		WHEN("creating a hidden file")
		{
			directory.create("watched/.hidden");
			THEN("it is ignored")
			{
				REQUIRE(directory.collect(0) == Events{});
			}
		}
	}

	GIVEN("A directory watched with a trailing slash")
	{
		WatchedDirectory directory;
		directory.write("watched/a.txt", "1");
		directory.write("watched/b.txt", "1");
		REQUIRE(directory.watch(true, "watched/") != 0);

		WHEN("modifying a file")
		{
			directory.write("watched/a.txt", "22");
			THEN("only that file is modified")
			{
				REQUIRE(directory.collect(1) == Events{"Modified a.txt"});
			}
		}

		WHEN("deleting a file")
		{
			std::filesystem::remove(directory.root / "watched/a.txt");
			THEN("it is deleted")
			{
				REQUIRE(directory.collect(1) == Events{"Deleted a.txt"});
			}
		}

		WHEN("removing the watch by its directory without the slash")
		{
			directory.watcher.remove(directory.root / "watched");
			directory.write("watched/a.txt", "22");
			THEN("no events are sent")
			{
				REQUIRE(directory.collect(0) == Events{});
			}
		}
	}

	GIVEN("Two directories with their own watches")
	{
		WatchedDirectory directory;
		directory.write("watched/file.txt", "1");
		REQUIRE(directory.watch() != 0);
		REQUIRE(directory.watch(true, "outside") != 0);

		WHEN("repeatedly moving a file between them")
		{
			THEN("it is always deleted, then added")
			{
				std::string from = "file.txt";
				std::string to = "../outside/file.txt";
				for (int i = 0; i < 10; ++i)
				{
					directory.rename("watched/" + from, "watched/" + to);
					REQUIRE(directory.collect(2) == Events{"Deleted " + from, "Added " + to});
					std::swap(from, to);
				}
			}
		}
	}

	GIVEN("A watched directory with a subdirectory that can't be read")
	{
		WatchedDirectory directory;
		directory.write("watched/file.txt", "1");
		directory.write("watched/sub/a.txt", "1");
		directory.write("watched/sub/b.txt", "1");
		REQUIRE(directory.watch() != 0);

		// Restore the permissions before testing anything so the directory can always be cleaned up.
		directory.permissions("watched/sub", std::filesystem::perms::none);
		const auto locked = directory.collect(0);
		directory.write("watched/file.txt", "22");
		const auto modified = directory.collect(1);
		directory.permissions("watched/sub", std::filesystem::perms::owner_all);
		const auto unlocked = directory.collect(0);

		THEN("only the changes outside of the subdirectory send events")
		{
			REQUIRE(locked == Events{});
			REQUIRE(modified == Events{"Modified file.txt"});
			REQUIRE(unlocked == Events{});

			AND_WHEN("deleting a file after the subdirectory can be read again")
			{
				std::filesystem::remove(directory.root / "watched/sub/a.txt");
				THEN("it is deleted")
				{
					REQUIRE(directory.collect(1) == Events{"Deleted sub/a.txt"});
				}
			}
		}
	}

	GIVEN("A watch with a callback that keeps its own state")
	{
		WatchedDirectory directory;
		std::vector<int> counts;
		REQUIRE(directory.watcher.add(directory.root / "watched", [&counts, count = 0](auto&&...) mutable { counts.push_back(++count); }) != 0);

		WHEN("sending multiple events")
		{
			directory.create("watched/a.txt");
			directory.collect(0);
			directory.create("watched/b.txt");
			directory.collect(0);
			THEN("the state is kept between events")
			{
				REQUIRE(counts == std::vector<int>{1, 2});
			}
		}
	}

	GIVEN("A watch with a callback that removes its own watch")
	{
		WatchedDirectory directory;
		uint32_t id = 0;
		int count = 0;
		id = directory.watcher.add(directory.root / "watched", [&](auto&&...)
		{
			directory.watcher.remove(id);
			++count;
		});
		REQUIRE(id != 0);

		WHEN("sending multiple events")
		{
			directory.create("watched/a.txt");
			directory.create("watched/b.txt");
			directory.collect(0);
			THEN("it is only called once")
			{
				REQUIRE(count == 1);
			}
		}
	}

	GIVEN("A regular file")
	{
		WatchedDirectory directory;
		directory.create("watched/file.txt");
		THEN("adding a watch fails")
		{
			REQUIRE(directory.watch(true, "watched/file.txt") == 0);
			REQUIRE(directory.watch(false, "watched/file.txt") == 0);
		}
	}

	GIVEN("A non-recursively watched directory")
	{
		WatchedDirectory directory;
		REQUIRE(directory.watch(false) != 0);

		WHEN("creating files in the directory and a subdirectory")
		{
			directory.create("watched/sub/ignored.txt");
			directory.create("watched/new.txt");
			THEN("only the file in the directory is added")
			{
				REQUIRE(directory.collect(1) == Events{"Added new.txt"});
			}
		}
	}

	GIVEN("A removed watch")
	{
		WatchedDirectory directory;
		const auto id = directory.watch();
		REQUIRE(id != 0);
		directory.watcher.remove(id);

		WHEN("creating a file")
		{
			directory.create("watched/new.txt");
			THEN("no events are sent")
			{
				REQUIRE(directory.collect(0) == Events{});
			}
		}
	}

	GIVEN("A directory that doesn't exist")
	{
		watch::FileWatch watcher;
		THEN("adding a watch fails")
		{
			REQUIRE(watcher.add("this/does/not/exist", [](auto&&...) {}) == 0);
		}
	}
}

#endif // PLATFORM_APPLE
