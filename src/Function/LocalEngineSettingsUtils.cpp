#include "Function/LocalEngineSettingsUtils.hpp"

#include "Function/LocalEngineFileOperations.hpp"
#include "Function/JsonUtils.hpp"

#include <sstream>

namespace LocalEngineSettingsUtils
{
std::filesystem::path settingsPath(const std::filesystem::path& enginePath)
{
  return enginePath.parent_path() / L"local_engine_settings.json";
}

bool load(const std::filesystem::path& enginePath, Settings& settings)
{
  return load(enginePath, settings, LocalEngineFileOperations::native());
}

bool load(const std::filesystem::path& enginePath,
          Settings& settings,
          LocalEngineFileOperations::IFileOperations& fileOperations)
{
  std::wstring json;
  if (!fileOperations.readTextFile(settingsPath(enginePath), json)) return false;

  std::wstring value;
  if (JsonUtils::extractJsonStringField(json, L"factionName", value)) settings.factionName = value;
  if (JsonUtils::extractJsonStringField(json, L"mainFaction", value)) settings.mainFaction = value;
  if (JsonUtils::extractJsonStringField(json, L"playerNumber", value)) settings.playerNumber = value;
  if (JsonUtils::extractJsonStringField(json, L"ordersPath", value)) settings.ordersPath = value;
  if (JsonUtils::extractJsonFieldValue(json, L"currentTurn", value))
  {
    try
    {
      settings.currentTurn = std::stoi(value);
    }
    catch (...)
    {
      return false;
    }
  }
  return true;
}

bool save(const std::filesystem::path& enginePath, const Settings& settings)
{
  return save(enginePath, settings, LocalEngineFileOperations::native());
}

bool save(const std::filesystem::path& enginePath,
          const Settings& settings,
          LocalEngineFileOperations::IFileOperations& fileOperations)
{
  std::wostringstream output;

  output << L"{\n"
          << L"  \"factionName\": \"" << JsonUtils::escapeJsonString(settings.factionName) << L"\",\n"
          << L"  \"mainFaction\": \"" << JsonUtils::escapeJsonString(settings.mainFaction) << L"\",\n"
          << L"  \"playerNumber\": \"" << JsonUtils::escapeJsonString(settings.playerNumber) << L"\",\n"
          << L"  \"ordersPath\": \"" << JsonUtils::escapeJsonString(settings.ordersPath) << L"\",\n"
          << L"  \"currentTurn\": " << settings.currentTurn << L"\n"
          << L"}\n";
  return fileOperations.writeTextFile(settingsPath(enginePath), output.str());
}
}
