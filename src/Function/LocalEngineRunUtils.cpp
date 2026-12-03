#include "Function/LocalEngineRunUtils.hpp"

#include "Function/LocalEngineFileOperations.hpp"
#include "Function/MonthUtils.hpp"
#include "Function/StringUtils.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <sstream>
#include <vector>

namespace
{
std::wstring trim(const std::wstring& value)
{
  return StringUtils::trimWhitespace(value);
}

bool parsePositiveNumber(const std::wstring& value, int& number)
{
  if (value.empty()) return false;
  for (wchar_t character : value)
  {
    if (character < L'0' || character > L'9') return false;
  }
  try
  {
    const unsigned long parsed = std::stoul(value);
    if (parsed > static_cast<unsigned long>(std::numeric_limits<int>::max())) return false;
    number = static_cast<int>(parsed);
    return number > 0;
  }
  catch (...)
  {
    return false;
  }
}

bool parseNonNegativeNumber(const std::wstring& value, int& number)
{
  if (value.empty()) return false;
  for (wchar_t character : value)
  {
    if (character < L'0' || character > L'9') return false;
  }
  try
  {
    const unsigned long parsed = std::stoul(value);
    if (parsed > static_cast<unsigned long>(std::numeric_limits<int>::max())) return false;
    number = static_cast<int>(parsed);
    return true;
  }
  catch (...)
  {
    return false;
  }
}

bool numberedFileFromPath(const std::filesystem::path& path,
                          const std::wstring& prefix,
                          int& number)
{
  const std::wstring name = path.filename().wstring();
  if (name.rfind(prefix, 0) != 0) return false;
  return parsePositiveNumber(name.substr(prefix.size()), number);
}

bool reportNumberFromPath(const std::filesystem::path& path, int& number)
{
  return numberedFileFromPath(path, L"report.", number);
}

bool templateNumberFromPath(const std::filesystem::path& path, int& number)
{
  return numberedFileFromPath(path, L"template.", number);
}

bool removeMatchingFiles(const std::filesystem::path& folder,
                         const std::function<bool(const std::filesystem::path&)>& predicate,
                         LocalEngineFileOperations::IFileOperations& fileOperations)
{
  std::vector<LocalEngineFileOperations::DirectoryEntry> entries;
  if (!fileOperations.listDirectory(folder, entries))
  {
    return false;
  }

  for (const auto& entry : entries)
  {
    if (entry.isRegularFile && predicate(entry.path) && !fileOperations.remove(entry.path))
      return false;
  }
  return true;
}

bool hasOrderFile(const std::filesystem::path& folder,
                  int factionNumber,
                  LocalEngineFileOperations::IFileOperations& fileOperations)
{
  const std::filesystem::path singular = folder / (L"order." + std::to_wstring(factionNumber));
  bool isFile = false;
  if (fileOperations.isRegularFile(singular, isFile) && isFile) return true;

  const std::filesystem::path plural = folder / (L"orders." + std::to_wstring(factionNumber));
  if (!fileOperations.isRegularFile(plural, isFile)) return false;
  return isFile;
}

int readTurnNumberFromFile(const std::filesystem::path& path,
                           const LocalEngineFileOperations::IFileOperations& fileOperations)
{
  std::wstring content;
  if (!fileOperations.readTextFile(path, content)) return 0;

  std::wistringstream input(content);
  std::wstring line;
  while (std::getline(input, line))
  {
    const std::wstring trimmedLine = trim(line);
    if (trimmedLine.rfind(L"TurnNumber:", 0) == 0)
    {
      int turn = 0;
      if (parseNonNegativeNumber(trim(trimmedLine.substr(11)), turn)) return turn;
    }
  }
  return 0;
}

bool updatePlayerOrderTurns(const std::filesystem::path& folder,
                            LocalEngineFileOperations::IFileOperations& fileOperations)
{
  const std::filesystem::path playerFile = folder / L"player.in";
  const int playersTurn = readTurnNumberFromFile(folder / L"players.in", fileOperations);
  bool playerFileExists = false;
  if (!fileOperations.exists(playerFile, playerFileExists))
  {
    return false;
  }
  if (!playerFileExists) return true;

  std::wstring content;
  if (!fileOperations.readTextFile(playerFile, content)) return false;

  std::vector<std::wstring> lines;
  std::wistringstream input(content);
  std::wstring line;
  int currentTurn = 0;
  int playerTurn = 0;
  bool foundTurn = false;
  while (std::getline(input, line))
  {
    lines.push_back(line);
    const std::wstring trimmedLine = trim(line);
    if (trimmedLine.rfind(L"TurnNumber:", 0) == 0)
    {
      foundTurn = parseNonNegativeNumber(trim(trimmedLine.substr(11)), playerTurn);
    }
  }
  if (!foundTurn) return false;

  currentTurn = (std::max)(playerTurn, playersTurn);

  bool updateCurrentFaction = false;
  for (std::wstring& currentLine : lines)
  {
    const std::wstring trimmedLine = trim(currentLine);
    if (trimmedLine.rfind(L"TurnNumber:", 0) == 0)
    {
      const std::size_t valueStart = currentLine.find(L"TurnNumber:") + 11;
      currentLine = currentLine.substr(0, valueStart) + L" " + std::to_wstring(currentTurn);
      continue;
    }

    if (trimmedLine.rfind(L"Faction:", 0) == 0)
    {
      int factionNumber = 0;
      updateCurrentFaction = parsePositiveNumber(trim(trimmedLine.substr(8)), factionNumber)
        && hasOrderFile(folder, factionNumber, fileOperations);
      continue;
    }

    if (updateCurrentFaction && trimmedLine.rfind(L"LastOrders:", 0) == 0)
    {
      int existingLastOrders = 0;
      const bool hasExistingLastOrders = parseNonNegativeNumber(trim(trimmedLine.substr(11)), existingLastOrders);
      const int updatedLastOrders = hasExistingLastOrders
        ? (std::max)(existingLastOrders, currentTurn)
        : currentTurn;
      const std::size_t valueStart = currentLine.find(L"LastOrders:") + 11;
      currentLine = currentLine.substr(0, valueStart) + L" " + std::to_wstring(updatedLastOrders);
    }
  }

  const std::filesystem::path temporaryFile = folder / L"player.in.tmp";
  std::wostringstream output;
  for (const std::wstring& outputLine : lines)
  {
    output << outputLine << L'\n';
  }
  if (!fileOperations.writeTextFile(temporaryFile, output.str())) return false;
  if (!fileOperations.remove(playerFile)) return false;
  return fileOperations.rename(temporaryFile, playerFile);
}

int readCurrentTurn(const std::filesystem::path& folder,
                    const LocalEngineFileOperations::IFileOperations& fileOperations)
{
  return readTurnNumberFromFile(folder / L"players.out", fileOperations);
}
}

namespace LocalEngineRunUtils
{
RunStatus prepareRun(const std::filesystem::path& enginePath)
{
  return prepareRun(enginePath, LocalEngineFileOperations::native());
}

RunStatus prepareRun(const std::filesystem::path& enginePath,
                     LocalEngineFileOperations::IFileOperations& fileOperations)
{
  const std::filesystem::path folder = enginePath.parent_path();
  bool isFolder = false;
  if (folder.empty() || !fileOperations.isDirectory(folder, isFolder) || !isFolder)
  {
    return RunStatus::EngineFolderError;
  }

  if (!removeMatchingFiles(folder, [](const std::filesystem::path& path)
  {
    return path.extension() == L".in";
  }, fileOperations))
  {
    return RunStatus::PreparationError;
  }

  std::vector<LocalEngineFileOperations::DirectoryEntry> entries;
  if (!fileOperations.listDirectory(folder, entries))
  {
    return RunStatus::PreparationError;
  }
  for (const auto& entry : entries)
  {
    if (!entry.isRegularFile || entry.path.extension() != L".out") continue;

    std::filesystem::path destination = entry.path;
    destination.replace_extension(L".in");
    if (!fileOperations.rename(entry.path, destination)) return RunStatus::PreparationError;
  }

  if (!updatePlayerOrderTurns(folder, fileOperations))
  {
    return RunStatus::PreparationError;
  }

  if (!removeMatchingFiles(folder, [](const std::filesystem::path& path)
  {
    int reportNumber = 0;
    int templateNumber = 0;
    return reportNumberFromPath(path, reportNumber)
      || templateNumberFromPath(path, templateNumber);
  }, fileOperations))
  {
    return RunStatus::PreparationError;
  }

  return RunStatus::Success;
}

FinalizeResult finalizeRun(const std::filesystem::path& enginePath,
                           const std::wstring& mainFactionText,
                           const std::filesystem::path& configuredReportsFolder,
                           const std::filesystem::path& fallbackReportsFolder)
{
  return finalizeRun(enginePath,
                     mainFactionText,
                     configuredReportsFolder,
                     fallbackReportsFolder,
                     LocalEngineFileOperations::native());
}

FinalizeResult finalizeRun(const std::filesystem::path& enginePath,
                           const std::wstring& mainFactionText,
                           const std::filesystem::path& configuredReportsFolder,
                           const std::filesystem::path& fallbackReportsFolder,
                           LocalEngineFileOperations::IFileOperations& fileOperations)
{
  const std::filesystem::path engineFolder = enginePath.parent_path();
  int mainFaction = 0;
  if (!trim(mainFactionText).empty() && !parsePositiveNumber(trim(mainFactionText), mainFaction))
  {
    return { RunStatus::ReportNotFound, {} };
  }

  if (mainFaction == 0)
  {
    int smallest = std::numeric_limits<int>::max();
    std::vector<LocalEngineFileOperations::DirectoryEntry> entries;
    if (!fileOperations.listDirectory(engineFolder, entries))
    {
      return { RunStatus::ReportReadError, {} };
    }
    for (const auto& entry : entries)
    {
      if (!entry.isRegularFile) continue;
      int candidate = 0;
      if (reportNumberFromPath(entry.path, candidate) && candidate > 2)
      {
        smallest = (std::min)(smallest, candidate);
      }
    }
    if (smallest == std::numeric_limits<int>::max()) return { RunStatus::ReportNotFound, {} };
    mainFaction = smallest;
  }

  const std::filesystem::path sourceReport = engineFolder / (L"report." + std::to_wstring(mainFaction));
  bool sourceReportIsRegularFile = false;
  if (!fileOperations.isRegularFile(sourceReport, sourceReportIsRegularFile) || !sourceReportIsRegularFile)
  {
    return { RunStatus::ReportNotFound, {} };
  }

  std::wstring reportText;
  if (!fileOperations.readTextFile(sourceReport, reportText)) return { RunStatus::ReportReadError, {} };

  std::wistringstream reportFile(reportText);
  std::wstring line;
  int reportMarkerLine = 0;
  std::wstring dateLine;
  while (std::getline(reportFile, line))
  {
    if (trim(line) == L"Atlantis Report For:")
    {
      reportMarkerLine = 1;
      continue;
    }
    if (reportMarkerLine > 0)
    {
      ++reportMarkerLine;
      if (reportMarkerLine == 3)
      {
        dateLine = trim(line);
        break;
      }
    }
  }

  const std::size_t comma = dateLine.find(L',');
  const std::size_t yearMarker = dateLine.find(L"Year", comma == std::wstring::npos ? 0 : comma + 1);
  if (comma == std::wstring::npos || yearMarker == std::wstring::npos)
  {
    return { RunStatus::InvalidReportDate, {} };
  }

  int month = 0;
  if (!MonthUtils::tryParseMonthName(trim(dateLine.substr(0, comma)), month))
  {
    return { RunStatus::InvalidReportDate, {} };
  }
  int year = 0;
  if (!parsePositiveNumber(trim(dateLine.substr(yearMarker + 4)), year))
  {
    return { RunStatus::InvalidReportDate, {} };
  }

  std::filesystem::path reportsFolder = configuredReportsFolder;
  bool reportsFolderIsDirectory = false;
  if (reportsFolder.empty()
      || !fileOperations.isDirectory(reportsFolder, reportsFolderIsDirectory)
      || !reportsFolderIsDirectory)
  {
    reportsFolder = fallbackReportsFolder;
    if (!fileOperations.createDirectories(reportsFolder)) return { RunStatus::ReportWriteError, {} };
  }

  const std::filesystem::path outputPath = reportsFolder /
    (L"report_" + std::to_wstring(mainFaction) + L"_" +
     (year < 100 ? (year < 10 ? L"00" : L"0") : L"") + std::to_wstring(year) + L"_" +
     (month < 10 ? L"0" : L"") + std::to_wstring(month) + L".txt");

  std::string reportContents;
  if (!fileOperations.readBinaryFile(sourceReport, reportContents)) return { RunStatus::ReportWriteError, {} };
  reportContents += "\n\n";

  const std::filesystem::path templatePath = engineFolder / (L"template." + std::to_wstring(mainFaction));
  std::string templateContents;
  if (fileOperations.readBinaryFile(templatePath, templateContents))
  {
    reportContents += templateContents;
  }
  if (!fileOperations.writeBinaryFile(outputPath, reportContents)) return { RunStatus::ReportWriteError, {} };

  return { RunStatus::Success, outputPath, mainFaction, readCurrentTurn(engineFolder, fileOperations) };
}
}
