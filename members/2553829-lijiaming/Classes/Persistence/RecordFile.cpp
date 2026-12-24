#include "RecordFile.h"

#include <array>
#include <atomic>
#include <cstdint>
#include <fstream>
#include <locale>
#include <sstream>
#include <system_error>
#include <utility>

namespace deckbuilder::persistence {
namespace {
constexpr std::size_t MaxPayload = 64 * 1024;

std::uint32_t checksum(std::string_view payload) {
  std::uint32_t crc = 0xffffffffu;
  for (unsigned char byte : payload) {
    crc ^= byte;
    for (int bit = 0; bit < 8; ++bit)
      crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
  }
  return ~crc;
}

struct TemporaryDirectory {
  std::filesystem::path path;
  ~TemporaryDirectory() {
    std::error_code error;
    std::filesystem::remove(path / "record", error);
    std::filesystem::remove(path, error);
  }
};
}  // namespace

FileStatus writeRecord(const std::filesystem::path& path, std::string_view kind,
                       std::string_view payload, unsigned version) {
  if (payload.size() > MaxPayload) return FileStatus::Corrupt;
  static std::atomic<unsigned> nextDirectory{0};
  std::error_code error;
  for (int attempt = 0; attempt < 64; ++attempt) {
    auto directory = path;
    directory += ".tmp-" + std::to_string(nextDirectory++);
    if (!std::filesystem::create_directory(directory, error)) {
      if (!error || error == std::errc::file_exists) continue;
      return FileStatus::IoError;
    }
    const TemporaryDirectory temporary{directory};
    const auto staged = temporary.path / "record";
    std::ofstream out(staged, std::ios::binary);
    out.imbue(std::locale::classic());
    out << kind << ' ' << version << ' ' << payload.size() << ' '
        << checksum(payload) << '\n';
    out.write(payload.data(), static_cast<std::streamsize>(payload.size()));
    out.close();
    if (!out) return FileStatus::IoError;
    std::filesystem::rename(staged, path, error);
    return error ? FileStatus::IoError : FileStatus::Ok;
  }
  return FileStatus::IoError;
}

FileRead readRecord(const std::filesystem::path& path, std::string_view kind,
                    unsigned latestVersion) {
  std::error_code error;
  if (!std::filesystem::exists(path, error))
    return {error ? FileStatus::IoError : FileStatus::Missing, {}};

  std::ifstream in(path, std::ios::binary);
  if (!in) return {FileStatus::IoError, {}};
  std::array<char, 128> header{};
  if (!in.getline(header.data(), static_cast<std::streamsize>(header.size())))
    return {in.bad() ? FileStatus::IoError : FileStatus::Corrupt, {}};

  std::istringstream fields(header.data());
  fields.imbue(std::locale::classic());
  std::string type;
  unsigned version = 0;
  if (!(fields >> type >> version) || type != kind)
    return {FileStatus::Corrupt, {}};
  if (version == 0 || version > latestVersion)
    return {FileStatus::UnsupportedVersion, {}};

  std::size_t length = 0;
  std::uint32_t expected = 0;
  if (!(fields >> length >> expected) || length > MaxPayload ||
      !(fields >> std::ws).eof())
    return {FileStatus::Corrupt, {}};

  std::string payload(length, '\0');
  in.read(payload.data(), static_cast<std::streamsize>(length));
  if (in.bad()) return {FileStatus::IoError, {}};
  if (!in || in.peek() != std::char_traits<char>::eof() ||
      checksum(payload) != expected)
    return {FileStatus::Corrupt, {}};
  if (in.bad()) return {FileStatus::IoError, {}};
  return {FileStatus::Ok, std::move(payload), version};
}
}  // namespace deckbuilder::persistence
