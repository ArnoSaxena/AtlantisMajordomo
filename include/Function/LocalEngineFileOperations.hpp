#pragma once

#include <filesystem>
#include <string>
#include <vector>

namespace LocalEngineFileOperations
{

struct DirectoryEntry
{
  std::filesystem::path path;
  bool isRegularFile { false };
};

class IFileOperations
{
public:
  virtual ~IFileOperations() = default;

  // Operations return false on I/O failure. Status queries return their result
  // through the output parameter.
  virtual bool isDirectory(const std::filesystem::path& path, bool& result) const = 0;
  virtual bool exists(const std::filesystem::path& path, bool& result) const = 0;
  virtual bool isRegularFile(const std::filesystem::path& path, bool& result) const = 0;
  virtual bool listDirectory(const std::filesystem::path& path, std::vector<DirectoryEntry>& entries) const = 0;
  virtual bool remove(const std::filesystem::path& path) = 0;
  virtual bool rename(const std::filesystem::path& source, const std::filesystem::path& destination) = 0;
  virtual bool copyFile(const std::filesystem::path& source, const std::filesystem::path& destination) = 0;
  virtual bool createDirectories(const std::filesystem::path& path) = 0;
  virtual bool readTextFile(const std::filesystem::path& path, std::wstring& content) const = 0;
  virtual bool writeTextFile(const std::filesystem::path& path, const std::wstring& content) = 0;
  virtual bool readBinaryFile(const std::filesystem::path& path, std::string& content) const = 0;
  virtual bool writeBinaryFile(const std::filesystem::path& path, const std::string& content) = 0;
};

IFileOperations& native();

} // namespace LocalEngineFileOperations
