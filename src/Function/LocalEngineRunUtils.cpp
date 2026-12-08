#include "Function/LocalEngineRunUtils.hpp"

#include "Function/LocalEngineFileOperations.hpp"
#include "Function/MonthUtils.hpp"
#include "Function/StringUtils.hpp"

#include <algorithm>
#include <functional>
#include <limits>
#include <set>
#include <sstream>
#include <string_view>
#include <utility>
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

struct PlayerOutput
{
  std::filesystem::path path;
  std::string content;
  std::string updated;
  int turn { 0 };
};

std::string_view trimAscii(std::string_view text)
{
  const auto first = text.find_first_not_of(" \t\r");
  if (first == std::string_view::npos) return {};
  return text.substr(first, text.find_last_not_of(" \t\r") - first + 1);
}

bool parseNumber(std::string_view text, int& number)
{
  text = trimAscii(text);
  if (text.empty()) return false;
  int result = 0;
  for (const char digit : text)
  {
    if (digit < '0' || digit > '9' || result > (std::numeric_limits<int>::max() - (digit - '0')) / 10)
      return false;
    result = result * 10 + digit - '0';
  }
  number = result;
  return true;
}

bool readPlayerTurn(const std::string& content, int& turn)
{
  std::size_t start = 0;
  while (start < content.size())
  {
    const std::size_t end = content.find('\n', start);
    const auto line = trimAscii(std::string_view(content).substr(
      start, end == std::string::npos ? std::string::npos : end - start));
    if (line.substr(0, 11) == "TurnNumber:")
      return parseNumber(line.substr(11), turn);
    if (end == std::string::npos) break;
    start = end + 1;
  }
  return false;
}

bool updatePlayerOutput(PlayerOutput& file, int currentTurn, const std::set<int>& factions,
                        std::set<int>& updatedFactions, bool updateTurn)
{
  bool selected = false;
  bool foundLastOrders = false;
  int currentFaction = 0;
  std::size_t start = 0;
  while (start < file.content.size())
  {
    const std::size_t newline = file.content.find('\n', start);
    const std::size_t end = newline == std::string::npos ? file.content.size() : newline;
    const std::string_view line(file.content.data() + start, end - start);
    const std::size_t keyStart = line.find_first_not_of(" \t");
    const auto field = keyStart == std::string_view::npos ? std::string_view {} : line.substr(keyStart);
    const bool turnLine = field.substr(0, 11) == "TurnNumber:";
    const bool factionLine = field.substr(0, 8) == "Faction:";
    const bool lastOrdersLine = field.substr(0, 11) == "LastOrders:";

    if (factionLine)
    {
      if (selected && !foundLastOrders) return false;
      currentFaction = 0;
      selected = parseNumber(field.substr(8), currentFaction) && factions.count(currentFaction) != 0;
      foundLastOrders = false;
    }

    const bool replaceValue = (turnLine && updateTurn) || (lastOrdersLine && selected);
    if (lastOrdersLine && selected)
    {
      if (foundLastOrders) return false;
      foundLastOrders = true;
      updatedFactions.insert(currentFaction);
    }
    if (replaceValue)
    {
      std::size_t valueStart = keyStart + 11;
      while (valueStart < line.size() && (line[valueStart] == ' ' || line[valueStart] == '\t')) ++valueStart;
      std::size_t valueEnd = line.size();
      while (valueEnd > valueStart && (line[valueEnd - 1] == ' ' || line[valueEnd - 1] == '\t' || line[valueEnd - 1] == '\r')) --valueEnd;
      file.updated.append(line.data(), valueStart);
      if (valueStart == keyStart + 11) file.updated.push_back(' ');
      file.updated += std::to_string(currentTurn);
      file.updated.append(line.data() + valueEnd, line.size() - valueEnd);
    }
    else
    {
      file.updated.append(line.data(), line.size());
    }
    if (newline == std::string::npos) break;
    file.updated.push_back('\n');
    start = newline + 1;
  }
  return !selected || foundLastOrders;
}

bool updatePlayerOrderTurns(const std::filesystem::path& folder,
                            const std::vector<LocalEngineFileOperations::DirectoryEntry>& entries,
                            LocalEngineFileOperations::IFileOperations& fileOperations)
{
  std::set<int> factions;
  bool hasPlayersOutput = false;
  bool hasPlayerOutput = false;
  for (const auto& entry : entries)
  {
    if (!entry.isRegularFile) continue;
    int number = 0;
    if (numberedFileFromPath(entry.path, L"order.", number) ||
        numberedFileFromPath(entry.path, L"orders.", number))
      factions.insert(number);
    if (entry.path.filename() == L"players.out") hasPlayersOutput = true;
    if (entry.path.filename() == L"player.out") hasPlayerOutput = true;
  }
  if (factions.empty() && !hasPlayerOutput) return true;
  if (!hasPlayersOutput && !hasPlayerOutput) return false;

  std::vector<PlayerOutput> files;
  for (const auto& [name, present] : {
         std::pair { L"players.out", hasPlayersOutput },
         std::pair { L"player.out", hasPlayerOutput } })
  {
    if (!present) continue;
    PlayerOutput file;
    file.path = folder / name;
    if (!fileOperations.readBinaryFile(file.path, file.content) || !readPlayerTurn(file.content, file.turn))
      return false;
    files.push_back(std::move(file));
  }

  const int currentTurn = files.front().turn;
  std::set<int> updatedFactions;
  for (auto& file : files)
  {
    const bool isLegacy = file.path.filename() == L"player.out";
    if (!updatePlayerOutput(file, currentTurn, factions, updatedFactions, isLegacy))
      return false;
  }
  if (updatedFactions != factions) return false;

  for (const auto& file : files)
  {
    if (file.updated == file.content) continue;
    std::filesystem::path temporaryFile = file.path;
    temporaryFile += L".tmp";
    bool alreadyExists = false;
    if (!fileOperations.exists(temporaryFile, alreadyExists) || alreadyExists) return false;
    if (!fileOperations.writeBinaryFile(temporaryFile, file.updated))
    {
      fileOperations.remove(temporaryFile);
      return false;
    }
    if (!fileOperations.rename(temporaryFile, file.path))
    {
      fileOperations.remove(temporaryFile);
      return false;
    }
  }
  return true;
}

int readCurrentTurn(const std::filesystem::path& folder,
                    const LocalEngineFileOperations::IFileOperations& fileOperations)
{
  return readTurnNumberFromFile(folder / L"players.out", fileOperations);
}
}

namespace LocalEngineRunUtils
{
LocalFolderStatus localFolderStatus(const std::filesystem::path& folder)
{
  return localFolderStatus(folder, LocalEngineFileOperations::native());
}

LocalFolderStatus localFolderStatus(const std::filesystem::path& folder,
                                    LocalEngineFileOperations::IFileOperations& fileOperations)
{
  bool exists = false;
  if (folder.empty() || !fileOperations.exists(folder, exists))
  {
    return LocalFolderStatus::Unavailable;
  }
  if (!exists)
  {
    return LocalFolderStatus::Missing;
  }
  bool isFolder = false;
  if (!fileOperations.isDirectory(folder, isFolder) || !isFolder)
  {
    return LocalFolderStatus::Unavailable;
  }
  return LocalFolderStatus::Existing;
}

bool copyOrders(const std::filesystem::path& enginePath,
                const std::filesystem::path& sourcePath,
                int factionNumber,
                std::filesystem::path& destination)
{
  return copyOrders(enginePath, sourcePath, factionNumber, destination, LocalEngineFileOperations::native());
}

bool copyOrders(const std::filesystem::path& enginePath,
                const std::filesystem::path& sourcePath,
                int factionNumber,
                std::filesystem::path& destination,
                LocalEngineFileOperations::IFileOperations& fileOperations)
{
  const std::filesystem::path folder = enginePath.parent_path();
  bool isFolder = false;
  if (enginePath.empty() || folder.empty() || factionNumber <= 0 ||
      !fileOperations.isDirectory(folder, isFolder) || !isFolder)
  {
    return false;
  }
  const auto target = folder / (L"orders." + std::to_wstring(factionNumber));
  if (!fileOperations.copyFile(sourcePath, target))
  {
    return false;
  }
  destination = target;
  return true;
}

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

  std::vector<LocalEngineFileOperations::DirectoryEntry> entries;
  if (!fileOperations.listDirectory(folder, entries))
  {
    return RunStatus::PreparationError;
  }
  if (!updatePlayerOrderTurns(folder, entries, fileOperations))
  {
    return RunStatus::PlayerStateError;
  }

  if (!removeMatchingFiles(folder, [](const std::filesystem::path& path)
  {
    return path.extension() == L".in";
  }, fileOperations))
  {
    return RunStatus::PreparationError;
  }

  entries.clear();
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
