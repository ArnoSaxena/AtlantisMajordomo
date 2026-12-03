#pragma once

#include <filesystem>
#include <string>

namespace LocalEngineFileOperations
{
class IFileOperations;
}

namespace LocalEngineSettingsUtils
{
struct Settings
{
  std::wstring factionName;
  std::wstring mainFaction;
  std::wstring playerNumber;
  std::wstring ordersPath;
  int currentTurn { 0 };
};

std::filesystem::path settingsPath(const std::filesystem::path& enginePath);
bool load(const std::filesystem::path& enginePath, Settings& settings);
bool load(const std::filesystem::path& enginePath,
          Settings& settings,
          LocalEngineFileOperations::IFileOperations& fileOperations);
bool save(const std::filesystem::path& enginePath, const Settings& settings);
bool save(const std::filesystem::path& enginePath,
          const Settings& settings,
          LocalEngineFileOperations::IFileOperations& fileOperations);
}
