// =============================================================================
//  ProfileStore.h  ·  本地档案（D 模块）
//  ---------------------------------------------------------------------------
//  只保存跨局需要保留的数据：
//      · 静音设置；
//      · 历史最佳分数 / 波次 / 击杀，以及已结算局数。
//
//  设计要点：
//      1. 文件读写全部封装在 ProfileStore，游戏逻辑不直接接触文件流；
//      2. 读取失败绝不把异常抛给主循环：损坏文件先尝试 .bak，再回退默认值；
//      3. 写入失败抛 ProfileIoError，由 Game 在边界捕获并提示；
//      4. 先写临时文件再原子替换，避免写到一半断电留下半个档案。
// =============================================================================
#pragma once

#include <filesystem>
#include <stdexcept>
#include <string>

namespace cwd {

struct ProfileData {
    int version = 1;
    bool muted = false;
    int runsCompleted = 0;
    int bestScore = 0;
    int bestWave = 0;
    int bestKills = 0;
};

// 档案异常层次：调用方既可以按具体类型处理，也可以统一捕获 ProfileError。
class ProfileError : public std::runtime_error {
public:
    explicit ProfileError(const std::string& message) : std::runtime_error(message) {}
};

class ProfileIoError : public ProfileError {
public:
    explicit ProfileIoError(const std::string& message) : ProfileError(message) {}
};

class ProfileFormatError : public ProfileError {
public:
    explicit ProfileFormatError(const std::string& message) : ProfileError(message) {}
};

class ProfileStore {
public:
    explicit ProfileStore(std::filesystem::path file = defaultPath());

    const ProfileData& data() const { return data_; }
    const std::wstring& lastWarning() const { return warning_; }
    const std::filesystem::path& path() const { return file_; }

    // 读取档案。缺文件时使用默认值；损坏 / 读失败时回退并写入 lastWarning()。
    // 这个函数不会因为档案内容或读写错误而抛出。
    void load();

    // 写档案。目录创建、打开临时文件、替换任意一步失败都会抛 ProfileIoError。
    void save();

    // 只在完整结算（失败或胜利）时调用。返回本次是否刷新了最高分。
    bool submitRun(int score, int wave, int kills);
    void setMuted(bool muted);

    // %LOCALAPPDATA%\CampusWordDefense\profile.ini
    static std::filesystem::path defaultPath();

private:
    ProfileData parseFile(const std::filesystem::path& path) const;
    std::filesystem::path sibling(const wchar_t* suffix) const;
    void archiveBadFile() const;
    bool backupCurrentFile() const;

    std::filesystem::path file_;
    ProfileData data_{};
    std::wstring warning_;
};

} // namespace cwd
