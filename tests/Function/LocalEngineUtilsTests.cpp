/*
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * File: LocalEngineUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include <filesystem>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>
#include "Function/LocalEngineFileOperations.hpp"
#include "Function/LocalEngineSettingsUtils.hpp"
#include "Function/LocalEngineFactionUtils.hpp"
#include "Function/LocalEngineRunUtils.hpp"

namespace fs = std::filesystem;

namespace
{
class TemporaryDirectory
{
public:
  TemporaryDirectory()
  {
    std::error_code ec;
    path = fs::temp_directory_path(ec) / (L"test_" + std::to_wstring(std::time(nullptr)) + L"_" + std::to_wstring(rand()));
    fs::create_directories(path, ec);
  }

  ~TemporaryDirectory()
  {
    std::error_code ec;
    fs::remove_all(path, ec);
  }

  fs::path path;
};

std::wstring readFile(const fs::path& filePath)
{
  std::wifstream file(filePath);
  if (!file.is_open()) return L"";
  std::wstringstream buffer;
  buffer << file.rdbuf();
  return buffer.str();
}

void writeFile(const fs::path& filePath, const std::wstring& content)
{
  std::wofstream file(filePath, std::ios::trunc);
  file << content;
}

class MockFileOperations : public LocalEngineFileOperations::IFileOperations
{
public:
  bool isDirectory(const fs::path& path, bool& result) const override
  {
    result = directories.find(path) != directories.end();
    return true;
  }

  bool exists(const fs::path& path, bool& result) const override
  {
    result = directories.find(path) != directories.end() || isRegularFilePath(path);
    return true;
  }

  bool isRegularFile(const fs::path& path, bool& result) const override
  {
    result = isRegularFilePath(path);
    return true;
  }

  bool listDirectory(const fs::path& path,
                     std::vector<LocalEngineFileOperations::DirectoryEntry>& entries) const override
  {
    if (failListDirectory || directories.find(path) == directories.end())
    {
      return false;
    }

    std::set<fs::path> childPaths;
    for (const auto& entry : directories)
    {
      if (entry.parent_path() == path) childPaths.insert(entry);
    }
    for (const auto& entry : textFiles)
    {
      if (entry.first.parent_path() == path) childPaths.insert(entry.first);
    }
    for (const auto& entry : binaryFiles)
    {
      if (entry.first.parent_path() == path) childPaths.insert(entry.first);
    }

    for (const fs::path& childPath : childPaths)
    {
      entries.push_back({ childPath, isRegularFilePath(childPath) });
    }
    return true;
  }

  bool remove(const fs::path& path) override
  {
    if (failRemove) return false;
    textFiles.erase(path);
    binaryFiles.erase(path);
    directories.erase(path);
    return true;
  }

  bool rename(const fs::path& source, const fs::path& destination) override
  {
    if (failRename || directories.find(destination.parent_path()) == directories.end())
    {
      return false;
    }

    bool foundSource = false;
    const auto textFile = textFiles.find(source);
    if (textFile != textFiles.end())
    {
      textFiles[destination] = textFile->second;
      textFiles.erase(textFile);
      foundSource = true;
    }
    const auto binaryFile = binaryFiles.find(source);
    if (binaryFile != binaryFiles.end())
    {
      binaryFiles[destination] = binaryFile->second;
      binaryFiles.erase(binaryFile);
      foundSource = true;
    }
    return foundSource;
  }

  bool createDirectories(const fs::path& path) override
  {
    if (failCreateDirectories || path.empty()) return false;
    directories.insert(path);
    return true;
  }

  bool readTextFile(const fs::path& path, std::wstring& content) const override
  {
    if (failReadTextFile) return false;
    const auto file = textFiles.find(path);
    if (file == textFiles.end()) return false;
    content = file->second;
    return true;
  }

  bool writeTextFile(const fs::path& path, const std::wstring& content) override
  {
    if (failWriteTextFile || directories.find(path.parent_path()) == directories.end()) return false;
    textFiles[path] = content;
    std::string binaryContent;
    binaryContent.reserve(content.size());
    for (wchar_t character : content)
    {
      binaryContent.push_back(static_cast<char>(character));
    }
    binaryFiles[path] = binaryContent;
    return true;
  }

  bool readBinaryFile(const fs::path& path, std::string& content) const override
  {
    if (failReadBinaryFile) return false;
    const auto file = binaryFiles.find(path);
    if (file == binaryFiles.end()) return false;
    content = file->second;
    return true;
  }

  bool writeBinaryFile(const fs::path& path, const std::string& content) override
  {
    if (failWriteBinaryFile || directories.find(path.parent_path()) == directories.end()) return false;
    binaryFiles[path] = content;
    return true;
  }

  bool isRegularFilePath(const fs::path& path) const
  {
    return textFiles.find(path) != textFiles.end() || binaryFiles.find(path) != binaryFiles.end();
  }

  std::set<fs::path> directories;
  std::map<fs::path, std::wstring> textFiles;
  std::map<fs::path, std::string> binaryFiles;
  bool failListDirectory { false };
  bool failRemove { false };
  bool failRename { false };
  bool failCreateDirectories { false };
  bool failReadTextFile { false };
  bool failWriteTextFile { false };
  bool failReadBinaryFile { false };
  bool failWriteBinaryFile { false };
};

void addReport(MockFileOperations& fileOperations,
               const fs::path& engineFolder,
               int factionNumber,
               const std::wstring& date,
               const std::string& binaryContents)
{
  const fs::path reportPath = engineFolder / (L"report." + std::to_wstring(factionNumber));
  fileOperations.textFiles[reportPath] =
    L"Atlantis Report For:\nFaction Name\n" + date + L"\n";
  fileOperations.binaryFiles[reportPath] = binaryContents;
}
}

TEST_CASE("LocalEngineSettingsUtils settingsPath returns correct filename")
{
  const fs::path enginePath = L"C:\\engine\\players.out";
  const fs::path expected = L"C:\\engine\\local_engine_settings.json";
  CHECK(LocalEngineSettingsUtils::settingsPath(enginePath) == expected);
}

TEST_CASE("LocalEngineSettingsUtils load returns false for missing file")
{
  MockFileOperations fileOperations;
  LocalEngineSettingsUtils::Settings settings;
  
  const fs::path enginePath = fs::path(L"engine") / L"players.out";
  bool success = LocalEngineSettingsUtils::load(enginePath, settings, fileOperations);
  
  CHECK(!success);
}

TEST_CASE("LocalEngineSettingsUtils save and load round-trip with all fields")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  
  LocalEngineSettingsUtils::Settings original;
  original.factionName = L"Atlantis \"The Wise\"";
  original.mainFaction = L"5";
  original.playerNumber = L"42";
  original.ordersPath = L"C:\\orders\\saved";
  original.currentTurn = 10;
  
  const fs::path enginePath = fs::path(L"engine") / L"players.out";
  bool saveSuccess = LocalEngineSettingsUtils::save(enginePath, original, fileOperations);
  CHECK(saveSuccess);
  
  LocalEngineSettingsUtils::Settings loaded;
  bool loadSuccess = LocalEngineSettingsUtils::load(enginePath, loaded, fileOperations);
  CHECK(loadSuccess);
  CHECK(loaded.factionName == L"Atlantis \"The Wise\"");
  CHECK(loaded.mainFaction == L"5");
  CHECK(loaded.playerNumber == L"42");
  CHECK(loaded.ordersPath == L"C:\\orders\\saved");
  CHECK(loaded.currentTurn == 10);
}

TEST_CASE("LocalEngineSettingsUtils save creates valid JSON")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");

  LocalEngineSettingsUtils::Settings settings;
  settings.factionName = L"Test";
  settings.mainFaction = L"3";
  settings.playerNumber = L"7";
  settings.ordersPath = L"orders";
  settings.currentTurn = 5;
  
  const fs::path enginePath = fs::path(L"engine") / L"players.out";
  const bool saveSuccess = LocalEngineSettingsUtils::save(enginePath, settings, fileOperations);
  
  REQUIRE(saveSuccess);
  const std::wstring content = fileOperations.textFiles.at(LocalEngineSettingsUtils::settingsPath(enginePath));
  CHECK(content.find(L"\"factionName\": \"Test\"") != std::wstring::npos);
  CHECK(content.find(L"\"mainFaction\": \"3\"") != std::wstring::npos);
  CHECK(content.find(L"\"playerNumber\": \"7\"") != std::wstring::npos);
  CHECK(content.find(L"\"ordersPath\": \"orders\"") != std::wstring::npos);
  CHECK(content.find(L"\"currentTurn\": 5") != std::wstring::npos);
}

TEST_CASE("LocalEngineSettingsUtils load with empty settings defaults to empty strings")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  const fs::path enginePath = fs::path(L"engine") / L"players.out";
  fileOperations.textFiles[LocalEngineSettingsUtils::settingsPath(enginePath)] = L"{}";
  
  LocalEngineSettingsUtils::Settings settings;
  bool success = LocalEngineSettingsUtils::load(enginePath, settings, fileOperations);
  
  CHECK(success);
  CHECK(settings.factionName == L"");
  CHECK(settings.mainFaction == L"");
  CHECK(settings.playerNumber == L"");
  CHECK(settings.ordersPath == L"");
  CHECK(settings.currentTurn == 0);
}

TEST_CASE("LocalEngineSettingsUtils load with partial JSON")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  const fs::path enginePath = fs::path(L"engine") / L"players.out";
  fileOperations.textFiles[LocalEngineSettingsUtils::settingsPath(enginePath)] =
    L"{ \"factionName\": \"MyFaction\", \"currentTurn\": 7 }";
  
  LocalEngineSettingsUtils::Settings settings;
  bool success = LocalEngineSettingsUtils::load(enginePath, settings, fileOperations);
  
  CHECK(success);
  CHECK(settings.factionName == L"MyFaction");
  CHECK(settings.mainFaction == L"");
  CHECK(settings.currentTurn == 7);
}

TEST_CASE("LocalEngineSettingsUtils load escapes special characters in faction name")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  
  LocalEngineSettingsUtils::Settings original;
  original.factionName = L"Faction \"With\" Quotes";
  original.mainFaction = L"5";
  
  const fs::path enginePath = fs::path(L"engine") / L"players.out";
  const bool saveSuccess = LocalEngineSettingsUtils::save(enginePath, original, fileOperations);
  REQUIRE(saveSuccess);
  
  LocalEngineSettingsUtils::Settings loaded;
  const bool loadSuccess = LocalEngineSettingsUtils::load(enginePath, loaded, fileOperations);
  
  CHECK(loadSuccess);
  CHECK(loaded.factionName == L"Faction \"With\" Quotes");
}

TEST_CASE("LocalEngineSettingsUtils load invalid currentTurn returns false")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  const fs::path enginePath = fs::path(L"engine") / L"players.out";
  fileOperations.textFiles[LocalEngineSettingsUtils::settingsPath(enginePath)] =
    L"{ \"currentTurn\": \"not_a_number\" }";
  
  LocalEngineSettingsUtils::Settings settings;
  bool success = LocalEngineSettingsUtils::load(enginePath, settings, fileOperations);
  
  CHECK(!success);
}

TEST_CASE("LocalEngineSettingsUtils save default currentTurn is zero")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  
  LocalEngineSettingsUtils::Settings settings;
  settings.factionName = L"Test";
  
  const fs::path enginePath = fs::path(L"engine") / L"players.out";
  const bool saveSuccess = LocalEngineSettingsUtils::save(enginePath, settings, fileOperations);
  
  REQUIRE(saveSuccess);
  const std::wstring content = fileOperations.textFiles.at(LocalEngineSettingsUtils::settingsPath(enginePath));
  CHECK(content.find(L"\"currentTurn\": 0") != std::wstring::npos);
}

TEST_CASE("LocalEngineSettingsUtils save returns false when writing settings fails")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  fileOperations.failWriteTextFile = true;
  LocalEngineSettingsUtils::Settings settings;
  const fs::path enginePath = fs::path(L"engine") / L"players.out";

  const bool saved = LocalEngineSettingsUtils::save(enginePath, settings, fileOperations);

  CHECK_FALSE(saved);
}

TEST_CASE("LocalEngineFactionUtils addFaction returns EmptyFactionName for empty name")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::EmptyFactionName);
}

TEST_CASE("LocalEngineFactionUtils addFaction returns PlayersFileMissing if file does not exist")
{
  TemporaryDirectory tmpDir;
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"MyFaction");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::PlayersFileMissing);
}

TEST_CASE("LocalEngineFactionUtils addFaction adds faction to empty players file")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"NewFaction");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::Added);
  
  const std::wstring content = readFile(playersPath);
  CHECK(content.find(L"Faction: new") != std::wstring::npos);
  CHECK(content.find(L"Name: NewFaction") != std::wstring::npos);
  CHECK(content.find(L"Email: NoAddress") != std::wstring::npos);
}

TEST_CASE("LocalEngineFactionUtils addFaction adds newline before new faction if file not empty")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"Faction: 1\nName: ExistingFaction");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"AnotherFaction");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::Added);
  
  const std::wstring content = readFile(playersPath);
  CHECK(content.find(L"ExistingFaction\nFaction: new") != std::wstring::npos);
}

TEST_CASE("LocalEngineFactionUtils addFaction detects duplicate name")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"Faction: 1\nName: ExistingFaction");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"ExistingFaction");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::DuplicateName);
}

TEST_CASE("LocalEngineFactionUtils addFaction trims faction name properly")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"Name:  TrimmedName  \r\n");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"TrimmedName");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::DuplicateName);
}

TEST_CASE("LocalEngineFactionUtils addFaction allows similar but different faction names")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"Name: Atlantis");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"Atlantis2");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::Added);
}

TEST_CASE("LocalEngineFactionUtils addFaction case-sensitive duplicate detection")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"Name: Atlantis");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"atlantis");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::Added);
}

TEST_CASE("LocalEngineFactionUtils addFaction ignores lines without Name: prefix")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"Faction: 1\nDescription: Atlantis\nAddress: test@example.com\nName: OtherName");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"Atlantis");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::Added);
}

TEST_CASE("LocalEngineFactionUtils addFaction multiple factions in file")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"Name: First\n\nName: Second\n\nName: Third");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"First");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::DuplicateName);
}

TEST_CASE("LocalEngineFactionUtils addFaction name at start of line only")
{
  TemporaryDirectory tmpDir;
  
  const fs::path playersPath = tmpDir.path / L"players.out";
  writeFile(playersPath, L"Name: ExistingFaction");
  
  const fs::path enginePath = tmpDir.path / L"game.in";
  auto result = LocalEngineFactionUtils::addFaction(enginePath, L"MyFactionName: TestValue");
  
  CHECK(result == LocalEngineFactionUtils::AddFactionResult::Added);
}

TEST_CASE("LocalEngineRunUtils prepareRun returns EngineFolderError for non-existent folder")
{
  MockFileOperations fileOperations;
  const fs::path enginePath = fs::path(L"engine") / L"game.in";
  auto result = LocalEngineRunUtils::prepareRun(enginePath, fileOperations);
  
  CHECK(result == LocalEngineRunUtils::RunStatus::EngineFolderError);
}

TEST_CASE("LocalEngineRunUtils prepareRun returns Success for empty engine folder")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  const fs::path enginePath = fs::path(L"engine") / L"game.in";
  auto result = LocalEngineRunUtils::prepareRun(enginePath, fileOperations);
  
  CHECK(result == LocalEngineRunUtils::RunStatus::Success);
}

TEST_CASE("LocalEngineRunUtils prepareRun removes .in files from folder")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  const fs::path inFile = fs::path(L"engine") / L"test.in";
  fileOperations.textFiles[inFile] = L"content";

  const fs::path enginePath = fs::path(L"engine") / L"game.in";
  auto result = LocalEngineRunUtils::prepareRun(enginePath, fileOperations);
  
  CHECK(result == LocalEngineRunUtils::RunStatus::Success);
  CHECK_FALSE(fileOperations.isRegularFilePath(inFile));
}

TEST_CASE("LocalEngineRunUtils prepareRun renames .out files to .in")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  const fs::path outFile = fs::path(L"engine") / L"test.out";
  fileOperations.textFiles[outFile] = L"content";

  const fs::path enginePath = fs::path(L"engine") / L"game.in";
  auto result = LocalEngineRunUtils::prepareRun(enginePath, fileOperations);
  
  CHECK(result == LocalEngineRunUtils::RunStatus::Success);
  CHECK_FALSE(fileOperations.isRegularFilePath(outFile));
  
  const fs::path inFile = fs::path(L"engine") / L"test.in";
  CHECK(fileOperations.isRegularFilePath(inFile));
}

TEST_CASE("LocalEngineRunUtils prepareRun updates player turns and removes report and template files")
{
  MockFileOperations fileOperations;
  const fs::path engineFolder = L"engine";
  fileOperations.directories.insert(engineFolder);
  const fs::path oldInput = engineFolder / L"stale.in";
  fileOperations.textFiles[oldInput] = L"stale";
  const fs::path playerOutput = engineFolder / L"player.out";
  fileOperations.textFiles[playerOutput] =
    L"TurnNumber: 3\nFaction: 4\nLastOrders: 2\nFaction: 5\nLastOrders: 3\n";
  const fs::path playersOutput = engineFolder / L"players.out";
  fileOperations.textFiles[playersOutput] = L"TurnNumber: 7\n";
  const fs::path orderFile = engineFolder / L"order.4";
  fileOperations.textFiles[orderFile] = L"orders";
  const fs::path reportFile = engineFolder / L"report.5";
  fileOperations.textFiles[reportFile] = L"report";
  const fs::path templateFile = engineFolder / L"template.4";
  fileOperations.textFiles[templateFile] = L"template";
  const fs::path invalidReportFile = engineFolder / L"report.invalid";
  fileOperations.textFiles[invalidReportFile] = L"keep";

  const auto status = LocalEngineRunUtils::prepareRun(engineFolder / L"game.in", fileOperations);

  CHECK(status == LocalEngineRunUtils::RunStatus::Success);
  CHECK_FALSE(fileOperations.isRegularFilePath(oldInput));
  CHECK_FALSE(fileOperations.isRegularFilePath(reportFile));
  CHECK_FALSE(fileOperations.isRegularFilePath(templateFile));
  CHECK(fileOperations.isRegularFilePath(invalidReportFile));
  const std::wstring updatedPlayerFile = fileOperations.textFiles.at(engineFolder / L"player.in");
  CHECK(updatedPlayerFile == L"TurnNumber: 7\nFaction: 4\nLastOrders: 7\nFaction: 5\nLastOrders: 3\n");
}

TEST_CASE("LocalEngineRunUtils prepareRun reports malformed player turn data")
{
  MockFileOperations fileOperations;
  const fs::path engineFolder = L"engine";
  fileOperations.directories.insert(engineFolder);
  fileOperations.textFiles[engineFolder / L"player.out"] = L"Faction: 4\nLastOrders: 2\n";

  const auto status = LocalEngineRunUtils::prepareRun(engineFolder / L"game.in", fileOperations);

  CHECK(status == LocalEngineRunUtils::RunStatus::PreparationError);
}

TEST_CASE("LocalEngineRunUtils finalizeRun returns ReportNotFound for non-existent engine folder")
{
  MockFileOperations fileOperations;
  const fs::path enginePath = fs::path(L"missing") / L"game.in";
  auto result = LocalEngineRunUtils::finalizeRun(enginePath, L"5", L"reports", L"fallback", fileOperations);
  
  CHECK(result.status == LocalEngineRunUtils::RunStatus::ReportNotFound);
}

TEST_CASE("LocalEngineRunUtils finalizeRun returns ReportNotFound when no reports exist")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  const fs::path enginePath = fs::path(L"engine") / L"game.in";
  auto result = LocalEngineRunUtils::finalizeRun(enginePath, L"5", L"reports", L"fallback", fileOperations);
  
  CHECK(result.status == LocalEngineRunUtils::RunStatus::ReportNotFound);
}

TEST_CASE("LocalEngineRunUtils finalizeRun returns InvalidReportDate for malformed header")
{
  MockFileOperations fileOperations;
  fileOperations.directories.insert(L"engine");
  const fs::path reportPath = fs::path(L"engine") / L"report.5";
  fileOperations.textFiles[reportPath] = L"Atlantis Report For:\nFaction Name\nNo valid date here";

  const fs::path enginePath = fs::path(L"engine") / L"game.in";
  auto result = LocalEngineRunUtils::finalizeRun(enginePath, L"5", L"reports", L"fallback", fileOperations);
  
  CHECK(result.status == LocalEngineRunUtils::RunStatus::InvalidReportDate);
}

TEST_CASE("LocalEngineRunUtils finalizeRun selects the lowest eligible report and combines its template")
{
  MockFileOperations fileOperations;
  const fs::path engineFolder = L"engine";
  const fs::path reportsFolder = L"reports";
  fileOperations.directories.insert(engineFolder);
  fileOperations.directories.insert(reportsFolder);
  addReport(fileOperations, engineFolder, 8, L"February, Year 8", "report 8");
  addReport(fileOperations, engineFolder, 5, L"January, Year 7", "report 5");
  addReport(fileOperations, engineFolder, 2, L"March, Year 6", "report 2");
  fileOperations.binaryFiles[engineFolder / L"template.5"] = "template";
  fileOperations.textFiles[engineFolder / L"players.out"] = L"TurnNumber: 11\n";

  const auto result = LocalEngineRunUtils::finalizeRun(
    engineFolder / L"game.in",
    L"",
    reportsFolder,
    L"fallback",
    fileOperations);

  CHECK(result.status == LocalEngineRunUtils::RunStatus::Success);
  CHECK(result.mainFaction == 5);
  CHECK(result.currentTurn == 11);
  const fs::path expectedReportPath = reportsFolder / L"report_5_007_01.txt";
  CHECK(result.reportPath == expectedReportPath);
  const std::string output = fileOperations.binaryFiles.at(result.reportPath);
  CHECK(output == "report 5\n\ntemplate");
}

TEST_CASE("LocalEngineRunUtils finalizeRun creates the fallback reports folder")
{
  MockFileOperations fileOperations;
  const fs::path engineFolder = L"engine";
  const fs::path fallbackFolder = L"fallback";
  fileOperations.directories.insert(engineFolder);
  addReport(fileOperations, engineFolder, 5, L"December, Year 12", "report");

  const auto result = LocalEngineRunUtils::finalizeRun(
    engineFolder / L"game.in",
    L"5",
    L"",
    fallbackFolder,
    fileOperations);

  CHECK(result.status == LocalEngineRunUtils::RunStatus::Success);
  CHECK(fileOperations.directories.find(fallbackFolder) != fileOperations.directories.end());
  const fs::path expectedReportPath = fallbackFolder / L"report_5_012_12.txt";
  CHECK(result.reportPath == expectedReportPath);
}

TEST_CASE("LocalEngineRunUtils finalizeRun rejects invalid main faction text")
{
  MockFileOperations fileOperations;

  const auto result = LocalEngineRunUtils::finalizeRun(
    fs::path(L"engine") / L"game.in",
    L"5x",
    L"reports",
    L"fallback",
    fileOperations);

  CHECK(result.status == LocalEngineRunUtils::RunStatus::ReportNotFound);
}

TEST_CASE("LocalEngineRunUtils finalizeRun reports output write failures")
{
  MockFileOperations fileOperations;
  const fs::path engineFolder = L"engine";
  const fs::path reportsFolder = L"reports";
  fileOperations.directories.insert(engineFolder);
  fileOperations.directories.insert(reportsFolder);
  fileOperations.failWriteBinaryFile = true;
  addReport(fileOperations, engineFolder, 5, L"January, Year 7", "report");

  const auto result = LocalEngineRunUtils::finalizeRun(
    engineFolder / L"game.in",
    L"5",
    reportsFolder,
    L"fallback",
    fileOperations);

  CHECK(result.status == LocalEngineRunUtils::RunStatus::ReportWriteError);
}

TEST_CASE("LocalEngineRunUtils finalizeRun reports source report read failures")
{
  MockFileOperations fileOperations;
  const fs::path engineFolder = L"engine";
  fileOperations.directories.insert(engineFolder);
  addReport(fileOperations, engineFolder, 5, L"January, Year 7", "report");
  fileOperations.failReadTextFile = true;

  const auto result = LocalEngineRunUtils::finalizeRun(
    engineFolder / L"game.in",
    L"5",
    L"reports",
    L"fallback",
    fileOperations);

  CHECK(result.status == LocalEngineRunUtils::RunStatus::ReportReadError);
}

TEST_CASE("LocalEngineRunUtils finalizeRun reports fallback directory creation failures")
{
  MockFileOperations fileOperations;
  const fs::path engineFolder = L"engine";
  fileOperations.directories.insert(engineFolder);
  addReport(fileOperations, engineFolder, 5, L"January, Year 7", "report");
  fileOperations.failCreateDirectories = true;

  const auto result = LocalEngineRunUtils::finalizeRun(
    engineFolder / L"game.in",
    L"5",
    L"",
    L"fallback",
    fileOperations);

  CHECK(result.status == LocalEngineRunUtils::RunStatus::ReportWriteError);
}

TEST_CASE("LocalEngineRunUtils FinalizeResult has default error status")
{
  LocalEngineRunUtils::FinalizeResult result;
  
  CHECK(result.status == LocalEngineRunUtils::RunStatus::ReportReadError);
  CHECK(result.mainFaction == 0);
  CHECK(result.currentTurn == 0);
}

TEST_CASE("LocalEngineRunUtils FinalizeResult can store values")
{
  LocalEngineRunUtils::FinalizeResult result;
  result.status = LocalEngineRunUtils::RunStatus::Success;
  result.mainFaction = 5;
  result.currentTurn = 10;
  result.reportPath = L"C:\\report.txt";
  
  CHECK(result.status == LocalEngineRunUtils::RunStatus::Success);
  CHECK(result.mainFaction == 5);
  CHECK(result.currentTurn == 10);
  CHECK(result.reportPath == L"C:\\report.txt");
}
