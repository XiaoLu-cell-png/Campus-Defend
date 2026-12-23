// =============================================================================
//  ProfileStore.cpp  ·  档案文件的读写、备份与容错
// =============================================================================
#include "ProfileStore.h"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <fstream>
#include <limits>
#include <system_error>
#include <utility>
#include <vector>

namespace cwd {
namespace {

std::string trim(const std::string& text) {
    const auto notSpace = [](unsigned char ch) {
        return ch != ' ' && ch != '\t' && ch != '\r' && ch != '\n';
    };
    auto begin = std::find_if(text.begin(), text.end(), notSpace);
    if (begin == text.end()) return {};
    auto end = std::find_if(text.rbegin(), text.rend(), notSpace).base();
    return std::string(begin, end);
}

// 只接受完整的十进制非负整数，拒绝 "12abc"、"-1" 和超出 int 的值。
bool parseNonNegativeInt(const std::string& raw, int& out) {
    if (raw.empty()) return false;
    long long value = 0;
    const char* begin = raw.data();
    const char* end = begin + raw.size();
    const auto result = std::from_chars(begin, end, value);
    if (result.ec != std::errc() || result.ptr != end) return false;
    if (value < 0 || value > std::numeric_limits<int>::max()) return false;
    out = static_cast<int>(value);
    return true;
}

std::string hexError(unsigned long code) {
    std::string text = "Win32 error ";
    text += std::to_string(code);
    return text;
}

// 判断某个候选档案路径是否可写：创建目录后放一个探测文件再删掉。
// 这样在受限账户、只读安装目录或受保护目录里，能尽早发现问题并换可用路径。
bool locationIsWritable(const std::filesystem::path& file) {
    std::error_code dirEc;
    const std::filesystem::path parent = file.parent_path();
    if (!parent.empty()) {
        std::filesystem::create_directories(parent, dirEc);
        if (dirEc) return false;
    }

    std::filesystem::path probe = file;
    probe += L".probe";
    std::ofstream out(probe, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) return false;
    out.close();
    std::error_code removeEc;
    std::filesystem::remove(probe, removeEc);
    return true;
}

} // namespace

ProfileStore::ProfileStore(std::filesystem::path file)
    : file_(std::move(file)) {}

std::filesystem::path ProfileStore::defaultPath() {
    std::vector<std::filesystem::path> candidates;

    // 首选用户本地应用数据目录；正常桌面环境里最合适，也不会污染源码目录。
    std::array<wchar_t, 32768> buffer{};
    const DWORD size = GetEnvironmentVariableW(L"LOCALAPPDATA", buffer.data(),
                                               static_cast<DWORD>(buffer.size()));
    if (size > 0 && size < buffer.size()) {
        candidates.push_back(std::filesystem::path(buffer.data()) /
                             L"CampusWordDefense" / L"profile.ini");
    }

    // 便携/受限环境：LOCALAPPDATA 写不进去时，退回 exe 所在目录。
    std::array<wchar_t, 32768> exeBuffer{};
    const DWORD exeSize = GetModuleFileNameW(nullptr, exeBuffer.data(),
                                             static_cast<DWORD>(exeBuffer.size()));
    if (exeSize > 0 && exeSize < exeBuffer.size()) {
        const std::filesystem::path exeDir =
            std::filesystem::path(std::wstring(exeBuffer.data(), exeSize))
                .parent_path();
        if (!exeDir.empty()) {
            candidates.push_back(exeDir / L"profile.ini");
        }
    }

    // 最后再兜底当前工作目录（极少数被服务方式拉起、没有 exe 路径的场景）。
    std::error_code cwdEc;
    const auto current = std::filesystem::current_path(cwdEc);
    if (!cwdEc) {
        candidates.push_back(current / L"profile.ini");
    }

    // 1) 已经存在且可写的档案：保留玩家之前的数据；
    // 2) 存在但只读的档案：至少能读出来展示；
    // 3) 都不存在：选第一个真正可写的位置，避免“能启动却每次都保存失败”。
    for (const auto& candidate : candidates) {
        std::error_code existsEc;
        if (std::filesystem::exists(candidate, existsEc) && !existsEc &&
            locationIsWritable(candidate)) {
            return candidate;
        }
    }
    for (const auto& candidate : candidates) {
        std::error_code existsEc;
        if (std::filesystem::exists(candidate, existsEc) && !existsEc) {
            return candidate;
        }
    }
    for (const auto& candidate : candidates) {
        if (locationIsWritable(candidate)) return candidate;
    }
    if (!candidates.empty()) return candidates.front();
    return std::filesystem::path(L"profile.ini");
}

std::filesystem::path ProfileStore::sibling(const wchar_t* suffix) const {
    const std::filesystem::path parent = file_.parent_path();
    const std::wstring name = file_.filename().wstring() + suffix;
    return parent.empty() ? std::filesystem::path(name) : parent / name;
}

ProfileData ProfileStore::parseFile(const std::filesystem::path& path) const {
    std::ifstream in(path, std::ios::binary);
    if (!in.is_open()) {
        throw ProfileIoError("cannot open profile for reading");
    }

    ProfileData data{};
    bool hasVersion = false;
    std::string line;
    int lineNo = 0;

    while (std::getline(in, line)) {
        ++lineNo;
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const std::string text = trim(line);
        if (text.empty() || text.front() == '#') continue;

        const std::size_t equal = text.find('=');
        if (equal == std::string::npos) {
            throw ProfileFormatError("malformed line " + std::to_string(lineNo));
        }

        const std::string key = trim(text.substr(0, equal));
        const std::string value = trim(text.substr(equal + 1));
        int number = 0;

        if (key == "version") {
            if (!parseNonNegativeInt(value, number) || number != 1) {
                throw ProfileFormatError("unsupported version at line " +
                                         std::to_string(lineNo));
            }
            data.version = number;
            hasVersion = true;
        } else if (key == "muted") {
            if (!parseNonNegativeInt(value, number) || number > 1) {
                throw ProfileFormatError("invalid muted flag at line " +
                                         std::to_string(lineNo));
            }
            data.muted = number == 1;
        } else if (key == "runs_completed") {
            if (!parseNonNegativeInt(value, number)) {
                throw ProfileFormatError("invalid runs_completed at line " +
                                         std::to_string(lineNo));
            }
            data.runsCompleted = number;
        } else if (key == "best_score") {
            if (!parseNonNegativeInt(value, number)) {
                throw ProfileFormatError("invalid best_score at line " +
                                         std::to_string(lineNo));
            }
            data.bestScore = number;
        } else if (key == "best_wave") {
            if (!parseNonNegativeInt(value, number)) {
                throw ProfileFormatError("invalid best_wave at line " +
                                         std::to_string(lineNo));
            }
            data.bestWave = number;
        } else if (key == "best_kills") {
            if (!parseNonNegativeInt(value, number)) {
                throw ProfileFormatError("invalid best_kills at line " +
                                         std::to_string(lineNo));
            }
            data.bestKills = number;
        }
        // 未知键按“以后版本新增的字段”处理，直接忽略，保证向后兼容。
    }

    if (in.bad()) {
        throw ProfileIoError("failed while reading profile");
    }
    if (!hasVersion) {
        throw ProfileFormatError("missing version");
    }
    return data;
}

void ProfileStore::archiveBadFile() const {
    // 损坏文件仍留有排查价值：另存为 .bad，随后主文件由默认值接管。
    std::error_code ec;
    const auto bad = sibling(L".bad");
    std::filesystem::copy_file(file_, bad,
                               std::filesystem::copy_options::overwrite_existing,
                               ec);
    // 归档失败时保留原文件，至少不主动丢掉用户数据。
    if (ec) return;
    std::error_code removeEc;
    std::filesystem::remove(file_, removeEc);
}

void ProfileStore::load() {
    warning_.clear();
    data_ = ProfileData{};

    std::error_code checkEc;
    const bool exists = std::filesystem::exists(file_, checkEc);
    if (checkEc) {
        warning_ = L"档案状态检查失败，已使用默认记录";
        return;
    }
    if (!exists) return;

    try {
        data_ = parseFile(file_);
        return;
    } catch (const ProfileFormatError&) {
        // 1) 优先尝试上一份完整备份；恢复成功也不立刻改写主文件，
        //    等下一次正常保存（完整结算或静音切换）再落盘。
        const auto backup = sibling(L".bak");
        std::error_code backupEc;
        if (std::filesystem::exists(backup, backupEc) && !backupEc) {
            try {
                data_ = parseFile(backup);
                warning_ = L"档案损坏，已从备份恢复";
                return;
            } catch (const ProfileError&) {
                // 备份也坏了，继续走默认值流程。
            }
        }
        // 2) 主文件和备份都不可用：归档坏文件，使用默认值。
        archiveBadFile();
        data_ = ProfileData{};
        warning_ = L"档案损坏，已恢复默认记录";
    } catch (const ProfileIoError&) {
        data_ = ProfileData{};
        warning_ = L"档案读取失败，已使用默认记录";
    }
}

bool ProfileStore::backupCurrentFile() const {
    // 只有当前主文件能被正确解析时才覆盖 .bak，避免把损坏内容盖到好备份上。
    std::error_code existsEc;
    if (!std::filesystem::exists(file_, existsEc) || existsEc) return true;
    try {
        (void)parseFile(file_);
    } catch (const ProfileError&) {
        return false;
    }
    std::error_code copyEc;
    std::filesystem::copy_file(file_, sibling(L".bak"),
                               std::filesystem::copy_options::overwrite_existing,
                               copyEc);
    return !copyEc;
}

void ProfileStore::save() {
    const std::filesystem::path parent = file_.parent_path();
    if (!parent.empty()) {
        std::error_code dirEc;
        std::filesystem::create_directories(parent, dirEc);
        if (dirEc) {
            throw ProfileIoError("cannot create profile directory");
        }
    }

    // 备份是 best-effort：备份失败不阻止本次主档案写入。
    (void)backupCurrentFile();

    const std::filesystem::path temp = sibling(L".tmp");
    std::ofstream out(temp, std::ios::binary | std::ios::trunc);
    if (!out.is_open()) {
        throw ProfileIoError("cannot open temporary profile for writing");
    }
    out << "version=" << 1 << '\n'
        << "muted=" << (data_.muted ? 1 : 0) << '\n'
        << "runs_completed=" << data_.runsCompleted << '\n'
        << "best_score=" << data_.bestScore << '\n'
        << "best_wave=" << data_.bestWave << '\n'
        << "best_kills=" << data_.bestKills << '\n';
    out.flush();
    if (!out.good()) {
        out.close();
        std::error_code removeEc;
        std::filesystem::remove(temp, removeEc);
        throw ProfileIoError("failed while writing profile");
    }
    out.close();

    // ReplaceExisting 在 Windows 上是原子替换的主要保障；失败时保留旧主文件。
    if (!MoveFileExW(temp.wstring().c_str(), file_.wstring().c_str(),
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        const unsigned long error = static_cast<unsigned long>(GetLastError());
        std::error_code removeEc;
        std::filesystem::remove(temp, removeEc);
        throw ProfileIoError("cannot replace profile: " + hexError(error));
    }
}

bool ProfileStore::submitRun(int score, int wave, int kills) {
    data_.runsCompleted += 1;
    const bool newBest = score > data_.bestScore;
    data_.bestScore = std::max(data_.bestScore, std::max(0, score));
    data_.bestWave = std::max(data_.bestWave, std::max(0, wave));
    data_.bestKills = std::max(data_.bestKills, std::max(0, kills));
    return newBest;
}

void ProfileStore::setMuted(bool muted) {
    data_.muted = muted;
}

} // namespace cwd
