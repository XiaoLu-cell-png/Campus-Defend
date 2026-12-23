// ProfileStore 单元测试：缺失、往返、损坏恢复、中文路径、写入失败。
#include "TestHarness.h"

#include "ui/ProfileStore.h"

#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>

namespace {

namespace fs = std::filesystem;

struct TempRoot {
    fs::path path;
    ~TempRoot() {
        std::error_code ec;
        fs::remove_all(path, ec);
    }
};

void writeText(const fs::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    out << text;
}

void testMissingFileUsesDefaults(const fs::path& root) {
    cwd::ProfileStore store(root / "missing.ini");
    store.load();
    TEST_CHECK(store.lastWarning().empty());
    TEST_CHECK_EQ(store.data().runsCompleted, 0);
    TEST_CHECK_EQ(store.data().bestScore, 0);
    TEST_CHECK_EQ(store.data().muted, false);
}

void testRoundTripAndBackup(const fs::path& root) {
    const fs::path file = root / "roundtrip.ini";

    cwd::ProfileStore first(file);
    first.load();
    first.setMuted(true);
    TEST_CHECK(first.submitRun(120, 4, 33));
    first.save();

    // 第二次保存后，.bak 应保留第一次保存的内容（runs=1, wave=4）。
    first.submitRun(80, 7, 10);
    first.save();

    cwd::ProfileStore second(file);
    second.load();
    TEST_CHECK(second.lastWarning().empty());
    TEST_CHECK_EQ(second.data().runsCompleted, 2);
    TEST_CHECK_EQ(second.data().bestScore, 120);
    TEST_CHECK_EQ(second.data().bestWave, 7);
    TEST_CHECK_EQ(second.data().bestKills, 33);
    TEST_CHECK_EQ(second.data().muted, true);
    TEST_CHECK(fs::exists(root / "roundtrip.ini.bak"));

    // 主文件损坏，应优先从 .bak 恢复第一次保存的数据。
    writeText(file, "version=1\nbest_score=-5\n");
    cwd::ProfileStore recovered(file);
    recovered.load();
    TEST_CHECK(!recovered.lastWarning().empty());
    TEST_CHECK_EQ(recovered.data().runsCompleted, 1);
    TEST_CHECK_EQ(recovered.data().bestScore, 120);
    TEST_CHECK_EQ(recovered.data().bestWave, 4);
    TEST_CHECK_EQ(recovered.data().muted, true);

    // 恢复后再次保存：不能把损坏主文件覆盖到 .bak，且重启后应读回新数据。
    recovered.submitRun(200, 9, 50);
    recovered.save();
    cwd::ProfileStore afterSave(file);
    afterSave.load();
    TEST_CHECK(afterSave.lastWarning().empty());
    TEST_CHECK_EQ(afterSave.data().runsCompleted, 2);
    TEST_CHECK_EQ(afterSave.data().bestScore, 200);
    TEST_CHECK_EQ(afterSave.data().bestWave, 9);
}

void testCorruptMainAndBackupFallBack(const fs::path& root) {
    const fs::path dir = root / "broken";
    fs::create_directories(dir);
    const fs::path file = dir / "profile.ini";
    writeText(file, "not a valid profile\n");
    writeText(dir / "profile.ini.bak", "version=1\nmuted=7\n");

    cwd::ProfileStore store(file);
    store.load();
    TEST_CHECK(!store.lastWarning().empty());
    TEST_CHECK_EQ(store.data().runsCompleted, 0);
    TEST_CHECK_EQ(store.data().bestScore, 0);
    TEST_CHECK(fs::exists(dir / "profile.ini.bad"));
}

void testChinesePathRoundTrip(const fs::path& root) {
    const fs::path file = root / L"中文路径测试" / L"profile.ini";
    cwd::ProfileStore first(file);
    first.setMuted(true);
    first.submitRun(88, 3, 9);
    first.save();

    cwd::ProfileStore second(file);
    second.load();
    TEST_CHECK(second.lastWarning().empty());
    TEST_CHECK_EQ(second.data().bestScore, 88);
    TEST_CHECK_EQ(second.data().bestWave, 3);
    TEST_CHECK_EQ(second.data().bestKills, 9);
}

void testSaveFailureThrowsIoError(const fs::path& root) {
    const fs::path blocker = root / "blocker";
    writeText(blocker, "x");
    // 把父路径占成普通文件，create_directories 必然失败。
    cwd::ProfileStore store(blocker / "profile.ini");
    bool threw = false;
    try {
        store.save();
    } catch (const cwd::ProfileIoError&) {
        threw = true;
    } catch (...) {
    }
    TEST_CHECK(threw);
}

} // namespace

int main() {
    TempRoot root;
    const auto stamp = std::chrono::steady_clock::now().time_since_epoch().count();
    root.path = fs::temp_directory_path() /
                ("cwd_profile_tests_" + std::to_string(stamp));
    std::error_code ec;
    fs::create_directories(root.path, ec);
    if (ec) {
        std::cerr << "cannot create temp root\n";
        return 2;
    }

    try {
        testMissingFileUsesDefaults(root.path);
        testRoundTripAndBackup(root.path);
        testCorruptMainAndBackupFallBack(root.path);
        testChinesePathRoundTrip(root.path);
        testSaveFailureThrowsIoError(root.path);
    } catch (const std::exception& e) {
        std::cerr << "[FAIL] unexpected exception: " << e.what() << '\n';
        return 2;
    }

    int result = 0;
    TEST_RUN(result);
    return result;
}
