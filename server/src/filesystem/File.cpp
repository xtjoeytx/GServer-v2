#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <ios>
#include <istream>
#include <iterator>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

#include <ztd/text.hpp>

#include <filesystem/File.h>
#include <utilities/Log.h>
#include <utilities/StringUtils.h>
#include <utilities/std/generator.h>

///////////////////////////////////////////////////////////////////////////////
namespace preagonal::fs
{
///////////////////////////////////////////////////////////////////////////////

template<size_t C>
static auto readGPacked(std::istream& stream) -> std::conditional_t<C <= 2, std::conditional_t<C == 1, uint8_t, uint16_t>, uint32_t>
{
	using ReturnType = std::conditional_t<C <= 2, std::conditional_t<C == 1, uint8_t, uint16_t>, uint32_t>;
	ReturnType result = 0;
	for (size_t i = 0; i < C; ++i)
	{
		char byte = 0;
		stream.read(&byte, 1);
		result |= (static_cast<ReturnType>(static_cast<uint8_t>(byte - 32)) << (i * 7));
	}
	return result;
}

std::string getANSIFileName(const std::filesystem::path& file)
{

#ifdef PLATFORM_WINDOWS
	return ztd::text::transcode(file.filename().native(), ztd::text::wide_utf16, ztd::text::windows_1252, ztd::text::replacement_handler);
#else
	// Attempt to check for existing Windows-1252 encoding.
	// ztd.text has a bug where it will infinite loop in the ztd::text::replacement_handler if the input is not valid UTF-8.
	// We do this by validating that we can decode as UTF-8, and, if not, just assume it's Windows-1252.
	// https://github.com/soasis/text/issues/50
	if (!ztd::text::validate_decodable_as(file.filename().native(), ztd::text::compat_utf8))
		return file.filename().string();

	return ztd::text::transcode(file.filename().native(), ztd::text::compat_utf8, ztd::text::windows_1252, ztd::text::replacement_handler);
#endif
}

std::filesystem::path fromANSIFileName(const std::string& file)
{
#ifdef PLATFORM_WINDOWS
	return std::filesystem::path{ztd::text::transcode(file, ztd::text::windows_1252, ztd::text::wide_utf16, ztd::text::replacement_handler)};
#else
	return std::filesystem::path{ztd::text::transcode(file, ztd::text::windows_1252, ztd::text::compat_utf8, ztd::text::replacement_handler)};
#endif
}

std::filesystem::path getHTMLEscapedFileName(const std::filesystem::path& file)
{
	using ST = std::filesystem::path::string_type;
	using VT = std::filesystem::path::value_type;

	const std::function<size_t(const ST&, size_t)> findFirstNotOfAlphaNumeric = [](const ST& native, const size_t pos) -> size_t
	{
		return native.find_first_not_of(TO_PLATFORM_STRING("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789."), pos);
	};
	const std::function<void(ST&, VT)> writeEncoded = [](ST& result, const VT ch)
	{
		result += std::format(TO_PLATFORM_STRING("{:03}"), static_cast<uint32_t>(ch));
	};

	auto& native = file.native();

	ST result;
	size_t oldpos = 0, pos = 0;
	while ((pos = findFirstNotOfAlphaNumeric(native, pos)) != ST::npos)
	{
		result.append(native.c_str() + oldpos, pos - oldpos);
		result.append(1, (VT)'%');
		writeEncoded(result, native[pos]);
		oldpos = ++pos;
	}
	if (oldpos < native.length())
		result.append(native.c_str() + oldpos);

	return result;
}

std::filesystem::path getHTMLUnescapedFileName(const std::filesystem::path& file)
{
	using ST = std::filesystem::path::string_type;
	//using VT = std::filesystem::path::value_type;
	using Elem = std::remove_cvref_t<ST>::value_type;
	using Traits = std::remove_cvref_t<ST>::traits_type;
	using SVT = std::basic_string_view<Elem, Traits>;

	std::function<void(ST&, SVT)> writeDecoded;

	const std::function<size_t(const ST&, size_t)> findFirstEscaped = [](const ST& native, const size_t pos) -> size_t
	{
		return native.find_first_of(TO_PLATFORM_STRING('%'), pos);
	};

#ifdef PLATFORM_WINDOWS
	writeDecoded = [](ST& result, const SVT code)
	{
		// We are in a wchar_t system, so first convert to ANSI so we can use string::toNumber.
		result += static_cast<Elem>(string::toNumber<int>(ztd::text::transcode(code, ztd::text::wide_utf16, ztd::text::windows_1252, ztd::text::replacement_handler)));
	};
#else
	writeDecoded = [](ST& result, const SVT code)
	{
		result += string::toNumber<Elem>(code);
	};
#endif

	auto& native = file.native();
	const SVT code{native};

	ST result;
	size_t oldpos = 0, pos = 0;
	while ((pos = findFirstEscaped(native, pos)) != ST::npos)
	{
		result.append(native.c_str() + oldpos, pos - oldpos);
		writeDecoded(result, code.substr(pos + 1, 3));
		oldpos = pos + 4;
		pos = oldpos;
	}
	if (oldpos < native.length())
		result.append(native.c_str() + oldpos, native.length() - oldpos);

	return result;
}

//----------------------------

bool File::open()
{
	if (m_inputStreamHandle)
		m_inputStreamHandle->close();

	auto fstream = std::make_unique<std::ifstream>();
	fstream->open(m_file, std::ios::binary | std::ios::in);

	// Sometimes there can be very weird OS issues where the first attempt to open fails.
	// No idea why.  If the permission was denied, briefly sleep and try one more time.
	if (!fstream->is_open() && errno == EACCES)
	{
		std::this_thread::sleep_for(1ms);
		fstream->open(m_file, std::ios::binary | std::ios::in);
	}

	// We failed to open the file.
	if (!fstream->is_open())
	{
		const std::string error{strerror(errno)};
		log::printLine(log::server, "** File '{}' read error: {}", m_file.string(), error);
	}

	fstream->seekg(0);

	m_inputStreamHandle = std::move(fstream);
	m_inputStream = dynamic_cast<std::ifstream*>(m_inputStreamHandle.get());

	return true;
}

void File::close()
{
	m_inputStream = nullptr;
	if (m_inputStreamHandle)
		m_inputStreamHandle->close();
}

std::vector<char> File::read()
{
	if (!opened() || finishedReading())
		return {};

	// Seek to the end and get the file size.
	m_inputStream->seekg(0, std::ios::end);
	const auto size = m_inputStream->tellg();

	// Seek to the start and read into the vector.
	std::vector<char> result(static_cast<size_t>(size));
	m_inputStream->seekg(0);
	m_inputStream->read(result.data(), size);
	return result;
}

std::vector<char> File::read(const std::size_t count)
{
	if (!opened() || finishedReading())
		return {};

	std::vector<char> result(count);
	if (count > 0)
	{
		m_inputStream->read(result.data(), static_cast<std::streamsize>(count));
		const auto amount = m_inputStream->gcount();
		result.resize(static_cast<size_t>(amount));
	}
	return result;
}

std::vector<uint8_t> File::readRaw()
{
	if (!opened() || finishedReading())
		return {};

	// Seek to the end and get the file size.
	m_inputStream->seekg(0, std::ios::end);
	const auto size = m_inputStream->tellg();

	// Seek to the start and read into the vector.
	std::vector<uint8_t> result(static_cast<size_t>(size));
	m_inputStream->seekg(0);
	m_inputStream->read(reinterpret_cast<char*>(result.data()), size);
	return result;
}

std::vector<uint8_t> File::readRaw(const std::size_t count)
{
	if (!opened() || finishedReading())
		return {};

	std::vector<uint8_t> result(count);
	if (count > 0)
	{
		m_inputStream->read(reinterpret_cast<char*>(result.data()), static_cast<std::streamsize>(count));
		const auto amount = m_inputStream->gcount();
		result.resize(static_cast<size_t>(amount));
	}
	return result;
}

std::string File::readChars(const std::size_t count)
{
	if (!opened() || finishedReading())
		return std::string{};

	std::string result;
	if (count > 0)
	{
		result.resize(count);

		m_inputStream->read(result.data(), static_cast<std::streamsize>(count));
		const auto amount = m_inputStream->gcount();
		result.resize(static_cast<size_t>(amount));
	}

	return result;
}

std::string File::readGString()
{
	if (!opened() || finishedReading())
		return std::string{};

	const size_t length = readPackedIntegral<1>();
	return readChars(length);
}

std::vector<char> File::readUntil(const std::string_view delimiter)
{
	if (delimiter.empty())
		return read();

	std::vector<char> result;

	if (opened() && !finishedReading())
	{
		constexpr size_t bufferSize = 4096;
		char buffer[bufferSize];
		const char delim = delimiter[0];

		do
		{
			// Read up to the start of the delimiter, or the full count of the buffer.
			m_inputStream->get(buffer, bufferSize, delim);

			// Append what we read to the result.
			const auto count = m_inputStream->gcount();
			result.insert(result.end(), buffer, buffer + count);

			// If the next character is the start of our delimiter, check if the full delimiter is there.
			if (!finishedReading() && m_inputStream->peek() == delim)
			{
				for (size_t i = 0; i < delimiter.length(); ++i)
				{
					buffer[i] = static_cast<char>(m_inputStream->get());
					if (finishedReading() || m_inputStream->peek() != delimiter[i + 1])
					{
						// We didn't find the full delimiter, add what we read to the result and continue.
						result.insert(result.end(), buffer, buffer + i + 1);
						break;
					}
				}

				// We found the full delimiter so stop reading.
				if (std::equal(buffer, buffer + delimiter.length(), delimiter.begin()))
					break;
			}
		}
		while (!finishedReading());
	}

	return result;
}

std::string File::readAsString()
{
	if (!opened() || finishedReading())
		return {};

	std::stringstream s;
	s << m_inputStream->rdbuf();
	return s.str();
}

std::string File::readLine()
{
	if (!opened() || finishedReading())
		return {};

	std::string result;
	std::getline(*m_inputStream, result);
	if (result.empty())
		return result;

	if (*result.crbegin() == '\r')
		result.pop_back();

	return result;
}

void File::readLine(std::string& buffer)
{
	buffer.clear();
	if (!opened() || finishedReading())
		return;

	std::getline(*m_inputStream, buffer);
	if (!buffer.empty() && *buffer.crbegin() == '\r')
		buffer.pop_back();
}

std::optional<std::string> File::readConfigLine(std::string_view key, std::string_view separator)
{
	if (!opened())
		return std::nullopt;

	setStreamPosition(0);
	std::string line;

	while (!finishedReading())
	{
		std::getline(*m_inputStream, line);
		if (string::trimLeft(line).starts_with(key))
		{
			const auto sep = line.find(separator);
			setStreamPosition(0);

			if (sep == std::string::npos)
				return {};

			std::string value{string::trim(line.substr(sep + separator.length()))};
			return value;
		}
	}

	setStreamPosition(0);
	return std::nullopt;
}

std::optional<std::string> File::readConfigSection(const std::string_view startKey, const std::string_view endKey)
{
	if (!opened())
		return std::nullopt;

	setStreamPosition(0);
	std::string section;
	std::string line;
	bool inSection = false;

	while (!finishedReading())
	{
		std::getline(*m_inputStream, line);
		if (string::trimLeft(line).starts_with(startKey))
		{
			inSection = true;
			continue;
		}

		if (inSection && string::trimLeft(line).starts_with(endKey))
			break;

		if (inSection)
			section += line + "\n";
	}

	if (!section.empty() && section.back() == '\n')
		section.pop_back();

	setStreamPosition(0);

	if (section.empty())
		return std::nullopt;
	return std::string{section};
}

std::generator<std::string> File::readAllLines()
{
	while (!finishedReading())
	{
		co_yield readLine();
	}
}

std::generator<std::string> File::readLinesUntilSectionEnd(const std::string_view endKey)
{
	while (!finishedReading())
	{
		std::string result = readLine();
		if (string::trim(result) == endKey)
			break;
		co_yield result;
	}
}

void File::skipUntil(const std::string_view delimiter) const
{
	size_t match = 0;

	while (!finishedReading())
	{
		const auto result = m_inputStream->get();
		if (result == std::istream::traits_type::eof())
			return;

		const char c = std::istream::traits_type::to_char_type(result);
		if (c == delimiter[match])
		{
			if (++match == delimiter.size())
				return;
			continue;
		}

		// Find the longest delimiter prefix that is also a suffix of
		// the characters matched so far, including this character.
		size_t fallback = std::min(match, delimiter.size() - 1);
		while (fallback > 0)
		{
			size_t i = 0;
			const auto test = (match + 1 - fallback + i) < match ? delimiter[match + 1 - fallback + i] : c;
			while (i < fallback && delimiter[i] == test)
				++i;

			if (i == fallback)
				break;

			--fallback;
		}

		match = fallback;
	}
}

size_t File::readIntoBuffer(uint8_t* buffer, const size_t count)
{
	if (!opened() || finishedReading())
		return 0;

	const auto as_char = reinterpret_cast<char*>(buffer);
	m_inputStream->read(as_char, static_cast<std::streamsize>(count));
	const auto amount = m_inputStream->gcount();
	return static_cast<size_t>(amount);
}

std::streampos File::getStreamPosition() const
{
	return m_inputStream->tellg();
}

File& File::setStreamPosition(const std::streampos& position)
{
	if (opened())
	{
		m_inputStream->clear();
		m_inputStream->seekg(position);
	}
	return *this;
}

File& File::setStreamPosition(const std::streamoff& offset, const std::ios_base::seekdir origin)
{
	if (opened())
	{
		m_inputStream->clear();
		m_inputStream->seekg(offset, origin);
	}
	return *this;
}

bool File::opened() const
{
	if (const auto inputStream = dynamic_cast<std::ifstream*>(m_inputStream); inputStream != nullptr)
		return inputStream->is_open();
	return false;
}

bool File::finishedReading() const
{
	if (m_inputStream == nullptr || !opened())
		return true;
	return m_inputStream->eof() || m_inputStream->fail() || m_inputStream->bad();
}

///////////////////////////////////////////////////////////////////////////////

static void removeNullTermination(std::span<const char>& input)
{
	if (!input.empty() && input.back() == '\0')
		input = input.subspan(0, input.size() - 1);
}

bool FileIO::open()
{
	return open(false);
}

bool FileIO::open(const bool truncate)
{
	// We want to write into a temp file and move it over the original when done, so record the file name of the temp file.
	m_tempFile = m_file;
	m_tempFile.concat(".partial");

	if (m_outputStreamHandle)
		m_outputStreamHandle->close();

	// Binary read/write mode.
	// binary | in | out = open for read/write and create new if not exists.
	// trunc = destroy contents.
	// app | ate = append to end of file and seek to the end on open.
	std::ios_base::openmode modeFlags = std::ios::binary | std::ios::in | std::ios::out;
	modeFlags |= (truncate ? std::ios::trunc : (std::ios::app | std::ios::ate));

	// If we are appending, copy the file contents to the temp file so we can append to it.
	if (!truncate && std::filesystem::exists(m_file))
		std::filesystem::copy_file(m_file, m_tempFile, std::filesystem::copy_options::overwrite_existing);

	auto fstream = std::make_unique<std::fstream>();
	fstream->open(m_tempFile, modeFlags);

	// Sometimes there can be very weird OS issues where the first attempt to open fails.
	// No idea why (maybe virus scanners locking the file?)
	// If the permission was denied, briefly sleep and try one more time.
	if (!fstream->is_open() && errno == EACCES)
	{
		std::this_thread::sleep_for(1ms);
		fstream->open(m_tempFile, modeFlags);
	}

	// We failed to open the file.
	if (!fstream->is_open())
	{
		const std::string error{strerror(errno)};
		log::printLine(log::server, "** File '{}' read error: {}", m_tempFile.string(), error);
	}

	m_outputStreamHandle = std::move(fstream);
	const auto outputStream = m_outputStreamHandle.get();
	m_inputStream = dynamic_cast<std::istream*>(outputStream);

	return true;
}

void FileIO::close()
{
	if (m_outputStreamHandle)
		m_outputStreamHandle->close();

	File::close();

	// Move the temp file over the destination file.
	if (!m_tempFile.empty() && std::filesystem::exists(m_tempFile))
	{
		std::error_code ec;
		std::filesystem::rename(m_tempFile, m_file, ec);
		if (ec)
			log::printLine(log::server, "** File '{}' write error: {}", m_file.string(), ec.message());

		m_tempFile.clear();
	}
}

bool FileIO::opened() const
{
	if (!m_outputStreamHandle)
		return false;
	return m_outputStreamHandle->is_open();
}

FileIO& FileIO::clear()
{
	open(true);
	return *this;
}

FileIO& FileIO::write(const std::span<const uint8_t> buffer)
{
	if (!opened())
		return *this;

	m_outputStreamHandle->write(reinterpret_cast<const char*>(buffer.data()), static_cast<std::streamsize>(buffer.size()));
	return *this;
}

FileIO& FileIO::write(std::span<const char> buffer)
{
	if (!opened())
		return *this;

	// Deal with char[] literals in the code.
	removeNullTermination(buffer);

	m_outputStreamHandle->write(buffer.data(), static_cast<std::streamsize>(buffer.size()));
	return *this;
}

FileIO& FileIO::writeLine()
{
	if (!opened())
		return *this;

	m_outputStreamHandle->write("\n", 1);
	return *this;
}

FileIO& FileIO::writeLine(std::span<const char> line)
{
	if (!opened())
		return *this;

	// Deal with char[] literals in the code.
	removeNullTermination(line);

	m_outputStreamHandle->write(line.data(), static_cast<std::streamsize>(line.size()));
	m_outputStreamHandle->write("\n", 1);
	return *this;
}

FileIO& FileIO::writeConfigLine(std::span<const char> key, std::span<const char> value, std::span<const char> separator)
{
	if (!opened())
		return *this;

	// Deal with char[] literals in the code.
	removeNullTermination(key);
	removeNullTermination(value);
	removeNullTermination(separator);

	m_outputStreamHandle->write(key.data(), static_cast<std::streamsize>(key.size()));
	m_outputStreamHandle->write(separator.data(), static_cast<std::streamsize>(separator.size()));
	m_outputStreamHandle->write(value.data(), static_cast<std::streamsize>(value.size()));
	m_outputStreamHandle->write("\n", 1);
	return *this;
}

FileIO& FileIO::writeConfigSection(std::span<const char> startKey, std::span<const char> section, std::span<const char> endKey)
{
	if (!opened())
		return *this;

	// Deal with char[] literals in the code.
	removeNullTermination(startKey);
	removeNullTermination(section);
	removeNullTermination(endKey);

	m_outputStreamHandle->write(startKey.data(), static_cast<std::streamsize>(startKey.size()));
	m_outputStreamHandle->write("\n", 1);

	if (!section.empty())
	{
		m_outputStreamHandle->write(section.data(), static_cast<std::streamsize>(section.size()));
		if (section.back() != '\n')
			m_outputStreamHandle->write("\n", 1);
	}

	m_outputStreamHandle->write(endKey.data(), static_cast<std::streamsize>(endKey.size()));
	m_outputStreamHandle->write("\n", 1);
	return *this;
}

FileIO& FileIO::flush()
{
	if (!opened())
		return *this;

	m_outputStreamHandle->flush();
	return *this;
}

///////////////////////////////////////////////////////////////////////////////

bool FileSimpleIO::open(const bool truncate)
{
	if (m_outputStreamHandle)
		m_outputStreamHandle->close();

	// Binary read/write mode.
	// binary | in | out = open for read/write and create new if not exists.
	// trunc = destroy contents.
	// app | ate = append to end of file and seek to the end on open.
	std::ios_base::openmode modeFlags = std::ios::binary | std::ios::in | std::ios::out;
	modeFlags |= (truncate ? std::ios::trunc : (std::ios::app | std::ios::ate));

	auto fstream = std::make_unique<std::fstream>();
	fstream->open(m_file, modeFlags);

	// Sometimes there can be very weird OS issues where the first attempt to open fails.
	// No idea why (maybe virus scanners locking the file?)
	// If the permission was denied, briefly sleep and try one more time.
	if (!fstream->is_open() && errno == EACCES)
	{
		std::this_thread::sleep_for(1ms);
		fstream->open(m_file, modeFlags);
	}

	// We failed to open the file.
	if (!fstream->is_open())
	{
		const std::string error{strerror(errno)};
		log::printLine(log::server, "** File '{}' read error: {}", m_file.string(), error);
	}

	m_outputStreamHandle = std::move(fstream);
	const auto outputStream = m_outputStreamHandle.get();
	m_inputStream = dynamic_cast<std::istream*>(outputStream);

	return true;
}

void FileSimpleIO::close()
{
	if (m_outputStreamHandle)
		m_outputStreamHandle->close();

	FileIO::close();
}

///////////////////////////////////////////////////////////////////////////////
} // end namespace preagonal::fs
