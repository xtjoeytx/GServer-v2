#ifdef PLATFORM_APPLE

#include <algorithm>
#include <cerrno>
#include <cstdint>
#include <filesystem>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <set>
#include <string>
#include <string_view>
#include <system_error>
#include <unordered_map>
#include <utility>
#include <vector>

#include <CoreServices/CoreServices.h>
#include <dispatch/dispatch.h>
#include <sys/stat.h>

#include <filesystem/FileSystemTypes.h>
#include <filesystem/watch/FileWatch.h>
#include <utilities/CommonTypes.h>
#include <utilities/Log.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal::fs::watch
{
///////////////////////////////////////////////////////////////////////////////

// How long FSEvents may hold on to events so it can group them together, in seconds.
static constexpr CFTimeInterval EventLatency = 0.01;

struct FileState
{
	ino_t inode = 0;
	off_t size = 0;
	timespec modified{};

	bool operator==(const FileState& other) const
	{
		return inode == other.inode && size == other.size
			&& modified.tv_sec == other.modified.tv_sec && modified.tv_nsec == other.modified.tv_nsec;
	}
};
using Snapshot = std::map<std::filesystem::path, FileState>;

struct Watch
{
	uint32_t watch_id = 0;
	std::filesystem::path dir;
	std::string real_dir;
	bool recursive = true;
	std::shared_ptr<watch_cb> callback;
	FSEventStreamRef stream = nullptr;

	// Only touched from the dispatch queue.
	Snapshot files;
	WatchOS* watch_os = nullptr;
};

struct WatchEvent
{
	uint32_t watch_id;
	std::filesystem::path dir;
	FileEventData data;
};

struct WatchOS
{
	dispatch_queue_t queue;

	// Only touched from the dispatch queue.
	std::vector<Watch*> watches;

	// Filled by the dispatch queue and drained by update().
	// Shared by all the watches so events stay in order when files move between them.
	std::mutex event_mutex;
	std::vector<WatchEvent> events;
};

/////////////////////////////

static std::filesystem::path joinPath(const std::filesystem::path& directory, const std::filesystem::path& relative)
{
	// Appending an empty path would add a trailing slash.
	return relative.empty() ? directory : directory / relative;
}

// Files inside "world/" have a parent path of "world", so remove any trailing slashes.
static std::filesystem::path trimPath(const std::filesystem::path& directory)
{
	return directory.has_filename() ? directory : directory.parent_path();
}

// Tests if a path is contained by a directory.  If not recursive, the path must be directly inside the directory.
static bool isInside(const std::filesystem::path& path, const std::filesystem::path& directory, const bool recursive)
{
	const auto parent = path.parent_path();
	if (parent == directory)
		return true;
	return recursive && std::mismatch(directory.begin(), directory.end(), parent.begin(), parent.end()).first == directory.end();
}

// Tests if an error means that a file doesn't exist, instead of us being unable to read it.
static bool isMissing(const int error)
{
	return error == ENOENT || error == ENOTDIR;
}

// Finds all the files in a directory.  Anything that exists but can't be read gets added to the unreadable list.
static void scan(const std::filesystem::path& directory, const bool recursive, Snapshot& files, std::set<std::filesystem::path>& unreadable)
{
	std::error_code ec;
	std::filesystem::directory_iterator iter{directory, ec};

	for (; !ec && iter != std::filesystem::directory_iterator{}; iter.increment(ec))
	{
		const auto& path = iter->path();

		std::error_code typeError;
		if (iter->symlink_status(typeError).type() == std::filesystem::file_type::directory)
		{
			if (recursive)
				scan(path, recursive, files, unreadable);
			continue;
		}

		if (path.filename().native().starts_with('.'))
			continue;

		struct stat info{};
		if (stat(path.c_str(), &info) != 0)
		{
			if (!isMissing(errno))
				unreadable.insert(path);
		}
		else if (S_ISREG(info.st_mode))
			files.emplace(path, FileState{info.st_ino, info.st_size, info.st_mtimespec});
	}

	if (ec && !isMissing(ec.value()))
		unreadable.insert(directory);
}

static std::vector<std::pair<std::filesystem::path, FileEventData>> compare(const Snapshot& before, const Snapshot& after)
{
	std::vector<std::pair<std::filesystem::path, FileEventData>> events;
	auto queue = [&events](const std::filesystem::path& path, const uint8_t event, const std::filesystem::path& oldPath = {})
	{
		FileEventData data;
		data.events.set(event);
		data.fileName = path.filename();
		data.oldFileName = oldPath.filename();
		events.emplace_back(path.parent_path(), std::move(data));
	};

	// Files that disappeared were either deleted or renamed.
	std::set<std::filesystem::path> deleted;
	std::unordered_map<ino_t, std::filesystem::path> missing;
	for (const auto& [path, state] : before)
	{
		if (after.contains(path))
			continue;
		deleted.insert(path);
		missing.insert_or_assign(state.inode, path);
	}

	// Pair up files renamed within the same directory.
	// Moves between directories are reported as a delete and an add.
	std::map<std::filesystem::path, std::filesystem::path> renamed;
	for (const auto& [path, state] : after)
	{
		if (const auto old = before.find(path); old != before.end() && old->second.inode == state.inode)
			continue;
		if (const auto iter = missing.find(state.inode); iter != missing.end() && iter->second.parent_path() == path.parent_path())
		{
			deleted.erase(iter->second);
			renamed.emplace(path, std::move(iter->second));
			missing.erase(iter);
		}
	}

	// Files are tracked by name, so deletes must be sent before adds.
	for (const auto& path : deleted)
		queue(path, FileEvent::Deleted);

	// Renames free up their old name, so they must also be sent before adds.
	for (const auto& [path, oldPath] : renamed)
		queue(path, FileEvent::Renamed, oldPath);

	for (const auto& [path, state] : after)
	{
		if (renamed.contains(path))
			continue;
		if (const auto old = before.find(path); old == before.end())
			queue(path, FileEvent::Added);
		else if (!(old->second == state))
			queue(path, FileEvent::Modified);
	}

	return events;
}

// Moves the files that are inside a directory from one snapshot to another.
static void extractDirectory(Snapshot& from, Snapshot& to, const std::filesystem::path& directory, const bool recursive)
{
	// Paths are sorted, so everything inside of the directory is grouped together.
	for (auto iter = from.lower_bound(directory); iter != from.end() && isInside(iter->first, directory, true);)
	{
		const auto current = iter++;
		if (isInside(current->first, directory, recursive))
			to.insert(from.extract(current));
	}
}

static void queueEvents(const Watch* watch, const Snapshot& before, const Snapshot& after)
{
	auto events = compare(before, after);

	std::scoped_lock guard{watch->watch_os->event_mutex};
	for (auto& [dir, data] : events)
		watch->watch_os->events.emplace_back(watch->watch_id, std::move(dir), std::move(data));
}

// Finds files that were moved, but whose old directory hasn't been rescanned yet.
// Files are tracked by name, so the delete has to be sent before the add, even if it is from another watch.
static void findMovedFiles(Watch* watch, Snapshot& before, Snapshot& after)
{
	std::set<std::filesystem::path> added;
	for (const auto& [path, state] : after)
	{
		if (!before.contains(path))
			added.insert(path.filename());
	}

	if (added.empty())
		return;

	auto isGone = [&added](const std::filesystem::path& path)
	{
		struct stat info{};
		return added.contains(path.filename()) && lstat(path.c_str(), &info) != 0 && isMissing(errno);
	};

	for (const auto other : watch->watch_os->watches)
	{
		Snapshot gone;
		for (auto iter = other->files.begin(); iter != other->files.end();)
		{
			const auto current = iter++;
			if (isGone(current->first))
				gone.insert(other->files.extract(current));
		}

		if (other == watch)
			before.merge(gone);
		else
			queueEvents(other, gone, {});
	}
	std::erase_if(after, [&isGone](const auto& file) { return isGone(file.first); });
}

// Rescans directories and queues events for everything that changed since the last time we looked.
static void refreshDirectories(Watch* watch, const std::map<std::filesystem::path, bool>& directories)
{
	Snapshot before;
	Snapshot after;
	std::set<std::filesystem::path> unreadable;
	for (const auto& [directory, recursive] : directories)
	{
		scan(directory, recursive, after, unreadable);
		extractDirectory(watch->files, before, directory, recursive);
	}

	// Not being able to read a file doesn't mean it was deleted, so keep what we know about it.
	for (const auto& path : unreadable)
	{
		for (auto iter = before.lower_bound(path); iter != before.end() && (iter->first == path || isInside(iter->first, path, true)); ++iter)
			after.insert(*iter);
	}

	findMovedFiles(watch, before, after);

	// Compare everything together so the events are ordered across directories.
	queueEvents(watch, before, after);
	watch->files.merge(after);
}

// Runs on the dispatch queue.
static void watchCallback(ConstFSEventStreamRef stream, void* info, size_t count, void* paths, const FSEventStreamEventFlags* flags, const FSEventStreamEventId* ids)
{
	const auto watch = static_cast<Watch*>(info);
	const auto eventPaths = static_cast<const char**>(paths);

	// The event flags are cumulative and don't tell us which side of a rename we are looking at.
	// Because of that, we only use the events to find out which directories need to be rescanned.
	std::map<std::filesystem::path, bool> directories;
	for (size_t i = 0; i < count; ++i)
	{
		std::filesystem::path directory;
		bool recursive = false;

		// FSEvents gives us the real path, so convert it back to the path we were asked to watch.
		std::string_view path{eventPaths[i]};
		if (path.starts_with(watch->real_dir) && path.substr(watch->real_dir.size()).starts_with('/'))
		{
			const std::filesystem::path relative{path.substr(watch->real_dir.size() + 1)};

			// Events were dropped, so everything inside of the directory has to be checked.
			if (flags[i] & kFSEventStreamEventFlagMustScanSubDirs)
			{
				directory = joinPath(watch->dir, relative);
				recursive = true;
			}
			// Moving a directory doesn't send events for the files inside of it.
			// Scan from the parent so we see the actual name of the directory on case-insensitive volumes.
			else
			{
				directory = joinPath(watch->dir, relative.parent_path());
				recursive = (flags[i] & kFSEventStreamEventFlagItemIsDir) != 0;
			}
		}
		// The event is for the watched directory itself.
		else
		{
			directory = watch->dir;
			recursive = true;
		}

		// FSEvents is always recursive, so ignore the events we didn't ask for.
		if (!watch->recursive)
		{
			if (directory != watch->dir)
				continue;
			recursive = false;
		}

		directories[directory] |= recursive;
	}

	// Skip directories that are handled by the recursive scan of a parent directory.
	std::map<std::filesystem::path, bool> unhandled;
	std::ranges::copy_if(directories, std::inserter(unhandled, unhandled.end()), [&directories](const auto& entry)
	{
		return std::ranges::none_of(directories, [&entry](const auto& other)
		{
			return other.second && other.first != entry.first && isInside(entry.first, other.first, true);
		});
	});

	refreshDirectories(watch, unhandled);
}

static void deleteWatch(WatchOS* watch_os, Watch* watch)
{
	// Tear down on the queue so we know a callback isn't using the watch.
	dispatch_sync(watch_os->queue, ^{
		FSEventStreamStop(watch->stream);
		FSEventStreamInvalidate(watch->stream);
		std::erase(watch_os->watches, watch);
	});
	FSEventStreamRelease(watch->stream);

	delete watch;
}

/////////////////////////////

FileWatch::FileWatch()
	: m_last_id(0)
{
	m_watch_os = std::make_unique<WatchOS>();
	m_watch_os->queue = dispatch_queue_create("preagonal.fs.watch", DISPATCH_QUEUE_SERIAL);
}

FileWatch::~FileWatch()
{
	removeAll();
	dispatch_release(m_watch_os->queue);
}

uint32_t FileWatch::add(const std::filesystem::path& directory, watch_cb callback, const bool recursive)
{
	DEBUGPRINT("[FS] Adding watch for directory: {}", directory.string());

	std::error_code ec;
	const auto realDirectory = std::filesystem::canonical(directory, ec);
	if (ec || !std::filesystem::is_directory(realDirectory, ec))
		return 0;

	auto watch = new Watch;
	watch->watch_id = ++m_last_id;
	watch->watch_os = m_watch_os.get();
	watch->dir = trimPath(directory);
	watch->real_dir = realDirectory.native();
	watch->recursive = recursive;
	watch->callback = std::make_shared<watch_cb>(std::move(callback));

	// Create the event stream.
	// kFSEventStreamCreateFlagFileEvents gives us events for individual files, instead of just their directories.
	// kFSEventStreamCreateFlagNoDefer sends the first event immediately instead of waiting for the latency to pass.
	const auto path = CFStringCreateWithFileSystemRepresentation(kCFAllocatorDefault, watch->real_dir.c_str());
	const auto paths = CFArrayCreate(kCFAllocatorDefault, (const void**)&path, 1, &kCFTypeArrayCallBacks);
	FSEventStreamContext context{0, watch, nullptr, nullptr, nullptr};
	watch->stream = FSEventStreamCreate(kCFAllocatorDefault, watchCallback, &context, paths, kFSEventStreamEventIdSinceNow, EventLatency, kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer);
	CFRelease(paths);
	CFRelease(path);

	if (watch->stream == nullptr)
	{
		delete watch;
		return 0;
	}

	FSEventStreamSetDispatchQueue(watch->stream, m_watch_os->queue);

	// Start the stream before the first scan so we can't miss a change.
	// Since we are blocking the queue, any events that come in will wait for the scan to finish.
	__block bool started = false;
	dispatch_sync(m_watch_os->queue, ^{
		if (!FSEventStreamStart(watch->stream))
			return;

		std::set<std::filesystem::path> unreadable;
		scan(watch->dir, watch->recursive, watch->files, unreadable);
		if (unreadable.contains(watch->dir))
			return;

		watch->watch_os->watches.push_back(watch);
		started = true;
	});

	if (!started)
	{
		deleteWatch(m_watch_os.get(), watch);
		return 0;
	}

	m_watchers.insert(std::make_pair(watch->watch_id, watch));
	return watch->watch_id;
}

void FileWatch::remove(const std::filesystem::path& directory)
{
	for (const auto& [id, watch] : m_watchers)
	{
		if (watch->dir == trimPath(directory))
		{
			remove(id);
			return;
		}
	}
}

void FileWatch::remove(const uint32_t watch_id)
{
	const auto i = m_watchers.find(watch_id);
	if (i == m_watchers.end())
		return;

	Watch* watch = i->second;
	m_watchers.erase(i);

	deleteWatch(m_watch_os.get(), watch);
}

void FileWatch::removeAll()
{
	for (const auto& [id, watch] : m_watchers)
		deleteWatch(m_watch_os.get(), watch);

	m_watchers.clear();
}

void FileWatch::update()
{
	// Take the events first, since callbacks are allowed to add or remove watches.
	std::vector<WatchEvent> events;
	{
		std::scoped_lock guard{m_watch_os->event_mutex};
		events.swap(m_watch_os->events);
	}

	// Execute callbacks for our queued data.
	for (const auto& [id, dir, data] : events)
	{
		// The watch may have been removed, possibly by a previous callback.
		const auto iter = m_watchers.find(id);
		if (iter == m_watchers.end())
			continue;

		// Keep the callback alive in case it removes its own watch.
		const auto callback = iter->second->callback;
		(*callback)(id, dir, data.fileName, data.oldFileName, data.events);
	}
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal::fs::watch

#endif // PLATFORM_APPLE
