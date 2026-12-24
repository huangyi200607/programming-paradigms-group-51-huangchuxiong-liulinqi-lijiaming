#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace deckbuilder::persistence {
enum class FileStatus { Ok, Missing, UnsupportedVersion, Corrupt, IoError };

struct FileRead {
  FileStatus status;
  std::string payload;
  unsigned version = 0;
};

FileStatus writeRecord(const std::filesystem::path& path, std::string_view kind,
                       std::string_view payload, unsigned version = 1);
FileRead readRecord(const std::filesystem::path& path, std::string_view kind,
                    unsigned latestVersion = 1);
}  // namespace deckbuilder::persistence
