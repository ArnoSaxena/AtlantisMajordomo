#pragma once

#include <filesystem>
#include <string>

namespace LocalEngineFileOperations
{
class IFileOperations;
}

namespace LocalEngineRunUtils
{
enum class LocalFolderStatus
{
  Existing,
  Missing,
  Unavailable,
};

LocalFolderStatus localFolderStatus(const std::filesystem::path& folder);
LocalFolderStatus localFolderStatus(const std::filesystem::path& folder,
                                    LocalEngineFileOperations::IFileOperations& fileOperations);

enum class RunStatus
{
  Success,
  EngineFolderError,
  PlayerStateError,
  PreparationError,
  ReportNotFound,
  InvalidReportDate,
  ReportReadError,
  ReportWriteError,
};

struct FinalizeResult
{
  RunStatus status { RunStatus::ReportReadError };
  std::filesystem::path reportPath;
  int mainFaction { 0 };
  int currentTurn { 0 };
};

bool copyOrders(const std::filesystem::path& enginePath,
                const std::filesystem::path& sourcePath,
                int factionNumber,
                std::filesystem::path& destination);
bool copyOrders(const std::filesystem::path& enginePath,
                const std::filesystem::path& sourcePath,
                int factionNumber,
                std::filesystem::path& destination,
                LocalEngineFileOperations::IFileOperations& fileOperations);
// Updates submitted factions' LastOrders in the current player output before rotating files.
RunStatus prepareRun(const std::filesystem::path& enginePath);
RunStatus prepareRun(const std::filesystem::path& enginePath,
                     LocalEngineFileOperations::IFileOperations& fileOperations);
FinalizeResult finalizeRun(const std::filesystem::path& enginePath,
                           const std::wstring& mainFactionText,
                           const std::filesystem::path& configuredReportsFolder,
                           const std::filesystem::path& fallbackReportsFolder);
FinalizeResult finalizeRun(const std::filesystem::path& enginePath,
                           const std::wstring& mainFactionText,
                           const std::filesystem::path& configuredReportsFolder,
                           const std::filesystem::path& fallbackReportsFolder,
                           LocalEngineFileOperations::IFileOperations& fileOperations);
}
