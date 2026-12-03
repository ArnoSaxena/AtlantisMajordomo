/*
 * Copyright (C) 2026 Arno Saxena
 *
 * Atlantis Majordomo
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 or later.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 *
 * File: StartupAutoLoadUtilsTests.cpp
 */

#include <catch2/catch_test_macros.hpp>
#include "AppConfig.hpp"
#include "Data/AppData.hpp"
#include "Function/StartupAutoLoadUtils.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace
{

template<typename Repository>
class EmptyRepositoryMock : public Repository
{
};

class ReportRepositoryMock : public ReportRepository
{
public:
  bool addFromFile(const std::wstring& filePath,
                   FactionRepository&,
                   RegionRepository&,
                   UnitRepository&,
                   UnitNewRepository&,
                   BattleRepository&,
                   EventRepository&,
                   ItemRepository&,
                   SkillRepository&,
                   StructureRepository&,
                   StructInfoRepository&,
                   OrderRepository&,
                   int,
                   const std::vector<std::wstring>&,
                   const std::vector<std::wstring>&,
                   bool syncFactionFromHeader) override
  {
    loadedFiles.push_back(filePath);
    syncFlags.push_back(syncFactionFromHeader);
    const auto result = loadResults.find(filePath);
    return result == loadResults.end() ? defaultLoadResult : result->second;
  }

  const std::wstring& getLastError() const override
  {
    return lastError;
  }

  bool defaultLoadResult { true };
  std::wstring lastError;
  std::vector<std::wstring> loadedFiles;
  std::vector<bool> syncFlags;
  std::map<std::wstring, bool> loadResults;
};

class FileOperationsMock : public StartupAutoLoadUtils::IFileOperations
{
public:
  bool exists(const std::filesystem::path& path) const override
  {
    return existingPaths.find(path) != existingPaths.end();
  }

  bool isDirectory(const std::filesystem::path& path) const override
  {
    return directories.find(path) != directories.end();
  }

  bool isRegularFile(const std::filesystem::path& path) const override
  {
    return regularFiles.find(path) != regularFiles.end();
  }

  std::vector<StartupAutoLoadUtils::DirectoryEntry> listDirectory(
    const std::filesystem::path& path) const override
  {
    listedDirectories.push_back(path);
    const auto entries = directoryEntries.find(path);
    return entries == directoryEntries.end()
      ? std::vector<StartupAutoLoadUtils::DirectoryEntry>{}
      : entries->second;
  }

  std::set<std::filesystem::path> existingPaths;
  std::set<std::filesystem::path> directories;
  std::set<std::filesystem::path> regularFiles;
  std::map<std::filesystem::path, std::vector<StartupAutoLoadUtils::DirectoryEntry>> directoryEntries;
  mutable std::vector<std::filesystem::path> listedDirectories;
};

struct StartupAutoLoadUtilsFixture
{
  ReportRepositoryMock reports;
  EmptyRepositoryMock<FactionRepository> factions;
  EmptyRepositoryMock<ItemRepository> items;
  EmptyRepositoryMock<SkillRepository> skills;
  EmptyRepositoryMock<RegionRepository> regions;
  EmptyRepositoryMock<UnitRepository> units;
  EmptyRepositoryMock<UnitNewRepository> newUnits;
  EmptyRepositoryMock<BattleRepository> battles;
  EmptyRepositoryMock<EventRepository> events;
  EmptyRepositoryMock<StructureRepository> structures;
  EmptyRepositoryMock<StructInfoRepository> structureInfo;
  EmptyRepositoryMock<OrderRepository> orders;
  AppData appData{
    AppData::Repositories{
      reports,
      factions,
      items,
      skills,
      regions,
      units,
      newUnits,
      battles,
      events,
      structures,
      structureInfo,
      orders
    }
  };
  AppConfig appConfig;
  FileOperationsMock fileOperations;

  StartupAutoLoadUtilsFixture()
  {
    appConfig.setDataFilePath(L"startup.dat");
    appConfig.setReportImportFolder(L"reports");
  }
};

} // namespace

TEST_CASE_METHOD(StartupAutoLoadUtilsFixture, "StartupAutoLoadUtils loads an existing configured data file without faction synchronization", "[StartupAutoLoadUtils]")
{
  const std::filesystem::path dataPath(L"startup.dat");
  fileOperations.existingPaths.insert(dataPath);
  fileOperations.regularFiles.insert(dataPath);

  const StartupAutoLoadUtils::AutoLoadResult result =
    StartupAutoLoadUtils::runAutoLoad(appData, appConfig, fileOperations);

  CHECK(result.dataFileError.empty());
  REQUIRE(reports.loadedFiles.size() == 1);
  CHECK(reports.loadedFiles.at(0) == L"startup.dat");
  REQUIRE(reports.syncFlags.size() == 1);
  const bool syncFactionFromHeader = reports.syncFlags.at(0);
  CHECK_FALSE(syncFactionFromHeader);
}

TEST_CASE_METHOD(StartupAutoLoadUtilsFixture, "StartupAutoLoadUtils reports configured data file load failures", "[StartupAutoLoadUtils]")
{
  const std::filesystem::path dataPath(L"startup.dat");
  fileOperations.existingPaths.insert(dataPath);
  fileOperations.regularFiles.insert(dataPath);
  reports.defaultLoadResult = false;
  reports.lastError = L"invalid report data";

  const StartupAutoLoadUtils::AutoLoadResult result =
    StartupAutoLoadUtils::runAutoLoad(appData, appConfig, fileOperations);

  CHECK(result.dataFileError ==
        L"Failed to auto-load the configured data file:\n\ninvalid report data");
}

TEST_CASE_METHOD(StartupAutoLoadUtilsFixture, "StartupAutoLoadUtils skips a configured data file that does not exist", "[StartupAutoLoadUtils]")
{
  const StartupAutoLoadUtils::AutoLoadResult result =
    StartupAutoLoadUtils::runAutoLoad(appData, appConfig, fileOperations);

  CHECK(reports.loadedFiles.empty());
  CHECK(result.dataFileError.empty());
}

TEST_CASE_METHOD(StartupAutoLoadUtilsFixture, "StartupAutoLoadUtils skips a configured data path that is not a regular file", "[StartupAutoLoadUtils]")
{
  const std::filesystem::path dataPath(L"startup.dat");
  fileOperations.existingPaths.insert(dataPath);

  const StartupAutoLoadUtils::AutoLoadResult result =
    StartupAutoLoadUtils::runAutoLoad(appData, appConfig, fileOperations);

  CHECK(reports.loadedFiles.empty());
  CHECK(result.dataFileError.empty());
}

TEST_CASE_METHOD(StartupAutoLoadUtilsFixture, "StartupAutoLoadUtils skips a missing report import folder", "[StartupAutoLoadUtils]")
{
  const StartupAutoLoadUtils::AutoLoadResult result =
    StartupAutoLoadUtils::runAutoLoad(appData, appConfig, fileOperations);

  CHECK(fileOperations.listedDirectories.empty());
  CHECK(reports.loadedFiles.empty());
  CHECK(result.reportLoadErrors.empty());
}

TEST_CASE_METHOD(StartupAutoLoadUtilsFixture, "StartupAutoLoadUtils skips a report import path that is not a directory", "[StartupAutoLoadUtils]")
{
  const std::filesystem::path reportFolder(L"reports");
  fileOperations.existingPaths.insert(reportFolder);

  const StartupAutoLoadUtils::AutoLoadResult result =
    StartupAutoLoadUtils::runAutoLoad(appData, appConfig, fileOperations);

  CHECK(fileOperations.listedDirectories.empty());
  CHECK(reports.loadedFiles.empty());
  CHECK(result.reportLoadErrors.empty());
}

TEST_CASE_METHOD(StartupAutoLoadUtilsFixture, "StartupAutoLoadUtils imports supported report extensions case-insensitively", "[StartupAutoLoadUtils]")
{
  const std::filesystem::path reportFolder(L"reports");
  fileOperations.existingPaths.insert(reportFolder);
  fileOperations.directories.insert(reportFolder);
  fileOperations.directoryEntries[reportFolder] = {
    { reportFolder / L"one.rep", true },
    { reportFolder / L"two.TXT", true },
    { reportFolder / L"three.Html", true },
    { reportFolder / L"four.HTM", true },
    { reportFolder / L"ignored.json", true },
    { reportFolder / L"subfolder.rep", false }
  };

  const StartupAutoLoadUtils::AutoLoadResult result =
    StartupAutoLoadUtils::runAutoLoad(appData, appConfig, fileOperations);

  const std::set<std::wstring> loadedFiles(reports.loadedFiles.begin(), reports.loadedFiles.end());
  const std::set<std::wstring> expectedFiles{
    (reportFolder / L"one.rep").wstring(),
    (reportFolder / L"two.TXT").wstring(),
    (reportFolder / L"three.Html").wstring(),
    (reportFolder / L"four.HTM").wstring()
  };
  CHECK(loadedFiles == expectedFiles);
  CHECK(reports.syncFlags.size() == 4);
  CHECK(result.reportLoadErrors.empty());
}

TEST_CASE_METHOD(StartupAutoLoadUtilsFixture, "StartupAutoLoadUtils reports failed imports by report filename", "[StartupAutoLoadUtils]")
{
  const std::filesystem::path reportFolder(L"reports");
  const std::filesystem::path reportPath = reportFolder / L"failed.rep";
  fileOperations.existingPaths.insert(reportFolder);
  fileOperations.directories.insert(reportFolder);
  fileOperations.directoryEntries[reportFolder] = { { reportPath, true } };
  reports.loadResults[reportPath.wstring()] = false;
  reports.lastError = L"could not parse report";

  const StartupAutoLoadUtils::AutoLoadResult result =
    StartupAutoLoadUtils::runAutoLoad(appData, appConfig, fileOperations);

  const std::vector<std::wstring> expectedErrors{
    L"failed.rep: could not parse report"
  };
  CHECK(result.reportLoadErrors == expectedErrors);
  REQUIRE(reports.syncFlags.size() == 1);
  CHECK(reports.syncFlags.at(0));
}

TEST_CASE("StartupAutoLoadUtils returns an empty report-folder message when there are no errors", "[StartupAutoLoadUtils]")
{
  const std::wstring message =
    StartupAutoLoadUtils::buildReportFolderErrorMessage({}, 5);

  CHECK(message.empty());
}

TEST_CASE("StartupAutoLoadUtils lists all report errors when they fit the limit", "[StartupAutoLoadUtils]")
{
  const std::vector<std::wstring> errors{ L"one.rep: error one", L"two.rep: error two" };

  const std::wstring message =
    StartupAutoLoadUtils::buildReportFolderErrorMessage(errors, 2);

  CHECK(message ==
        L"Some reports failed to auto-load from the configured report folder:\n\n"
        L"one.rep: error one\n"
        L"two.rep: error two\n");
}

TEST_CASE("StartupAutoLoadUtils truncates report errors beyond the entry limit", "[StartupAutoLoadUtils]")
{
  const std::vector<std::wstring> errors{
    L"one.rep: error one",
    L"two.rep: error two",
    L"three.rep: error three"
  };

  const std::wstring message =
    StartupAutoLoadUtils::buildReportFolderErrorMessage(errors, 2);

  CHECK(message ==
        L"Some reports failed to auto-load from the configured report folder:\n\n"
        L"one.rep: error one\n"
        L"two.rep: error two\n"
        L"...and more\n");
}

TEST_CASE("StartupAutoLoadUtils appends the more-errors marker when the limit is zero", "[StartupAutoLoadUtils]")
{
  const std::vector<std::wstring> errors{ L"one.rep: error one" };

  const std::wstring message =
    StartupAutoLoadUtils::buildReportFolderErrorMessage(errors, 0);

  CHECK(message ==
        L"Some reports failed to auto-load from the configured report folder:\n\n"
        L"...and more\n");
}
