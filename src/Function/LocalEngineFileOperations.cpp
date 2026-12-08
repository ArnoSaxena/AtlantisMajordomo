#include "Function/LocalEngineFileOperations.hpp"

#include <fstream>
#include <sstream>

namespace
{

class NativeFileOperations : public LocalEngineFileOperations::IFileOperations
{
public:
  bool isDirectory(const std::filesystem::path& path, bool& result) const override
  {
    std::error_code error;
    result = std::filesystem::is_directory(path, error);
    return !error;
  }

  bool exists(const std::filesystem::path& path, bool& result) const override
  {
    std::error_code error;
    result = std::filesystem::exists(path, error);
    return !error;
  }

  bool isRegularFile(const std::filesystem::path& path, bool& result) const override
  {
    std::error_code error;
    result = std::filesystem::is_regular_file(path, error);
    return !error;
  }

  bool listDirectory(const std::filesystem::path& path,
                     std::vector<LocalEngineFileOperations::DirectoryEntry>& entries) const override
  {
    std::error_code error;
    std::filesystem::directory_iterator current(path, error);
    if (error)
    {
      return false;
    }

    const std::filesystem::directory_iterator end;
    while (current != end)
    {
      const std::filesystem::path entryPath = current->path();
      const bool regularFile = current->is_regular_file(error);
      if (error)
      {
        return false;
      }

      entries.push_back({ entryPath, regularFile });
      current.increment(error);
      if (error)
      {
        return false;
      }
    }

    return true;
  }

  bool remove(const std::filesystem::path& path) override
  {
    std::error_code error;
    std::filesystem::remove(path, error);
    return !error;
  }

  bool rename(const std::filesystem::path& source, const std::filesystem::path& destination) override
  {
    std::error_code error;
    std::filesystem::rename(source, destination, error);
    return !error;
  }

  bool copyFile(const std::filesystem::path& source, const std::filesystem::path& destination) override
  {
    std::error_code error;
    const bool destinationExists = std::filesystem::exists(destination, error);
    if (error) return false;
    if (destinationExists)
    {
      const bool sameFile = std::filesystem::equivalent(source, destination, error);
      if (error) return false;
      if (sameFile) return std::filesystem::is_regular_file(source, error) && !error;
    }
    return std::filesystem::copy_file(source, destination,
                                      std::filesystem::copy_options::overwrite_existing, error) && !error;
  }

  bool createDirectories(const std::filesystem::path& path) override
  {
    std::error_code error;
    std::filesystem::create_directories(path, error);
    return !error;
  }

  bool readTextFile(const std::filesystem::path& path, std::wstring& content) const override
  {
    std::wifstream input(path);
    if (!input.is_open())
    {
      return false;
    }

    std::wstringstream buffer;
    buffer << input.rdbuf();
    if (input.bad())
    {
      return false;
    }

    content = buffer.str();
    return true;
  }

  bool writeTextFile(const std::filesystem::path& path, const std::wstring& content) override
  {
    std::wofstream output(path, std::ios::trunc);
    if (!output.is_open())
    {
      return false;
    }

    output << content;
    output.close();
    return static_cast<bool>(output);
  }

  bool readBinaryFile(const std::filesystem::path& path, std::string& content) const override
  {
    std::ifstream input(path, std::ios::binary);
    if (!input.is_open())
    {
      return false;
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad())
    {
      return false;
    }

    content = buffer.str();
    return true;
  }

  bool writeBinaryFile(const std::filesystem::path& path, const std::string& content) override
  {
    std::ofstream output(path, std::ios::binary | std::ios::trunc);
    if (!output.is_open())
    {
      return false;
    }

    output.write(content.data(), static_cast<std::streamsize>(content.size()));
    output.close();
    return static_cast<bool>(output);
  }
};

} // namespace

namespace LocalEngineFileOperations
{

IFileOperations& native()
{
  static NativeFileOperations operations;
  return operations;
}

} // namespace LocalEngineFileOperations
