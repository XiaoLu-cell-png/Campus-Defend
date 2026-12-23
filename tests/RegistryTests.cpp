// FactoryRegistry 单元测试：模板注册、虚派发、析构、错误路径。
#include "TestHarness.h"

#include "core/FactoryRegistry.h"

#include <memory>
#include <stdexcept>

namespace {

enum class Kind { A, B, C };

struct Base {
    virtual ~Base() = default;
    virtual int id() const = 0;
};

int aliveB = 0;

struct DerivedA final : Base {
    int id() const override { return 1; }
};

struct DerivedB final : Base {
    DerivedB() { ++aliveB; }
    ~DerivedB() override { --aliveB; }
    int id() const override { return 2; }
};

struct NotDerived {};

void testCreateAndVirtualDispatch() {
    cwd::FactoryRegistry<Kind, Base> registry;
    registry.registerType<DerivedA>(Kind::A);
    registry.registerType<DerivedB>(Kind::B);
    TEST_CHECK_EQ(registry.size(), static_cast<std::size_t>(2));
    TEST_CHECK(registry.contains(Kind::A));
    TEST_CHECK(!registry.contains(Kind::C));

    std::unique_ptr<Base> a = registry.create(Kind::A);
    std::unique_ptr<Base> b = registry.create(Kind::B);
    TEST_CHECK_EQ(a->id(), 1);
    TEST_CHECK_EQ(b->id(), 2);
    // 每次 create 都应是独立对象。
    std::unique_ptr<Base> a2 = registry.create(Kind::A);
    TEST_CHECK(a.get() != a2.get());
}

void testVirtualDestructorThroughBasePointer() {
    aliveB = 0;
    {
        cwd::FactoryRegistry<Kind, Base> registry;
        registry.registerType<DerivedB>(Kind::B);
        std::unique_ptr<Base> object = registry.create(Kind::B);
        TEST_CHECK_EQ(aliveB, 1);
        TEST_CHECK_EQ(object->id(), 2);
    }
    TEST_CHECK_EQ(aliveB, 0);
}

void testErrors() {
    cwd::FactoryRegistry<Kind, Base> registry;
    registry.registerType<DerivedA>(Kind::A);

    bool duplicateThrew = false;
    try {
        registry.registerType<DerivedB>(Kind::A);
    } catch (const std::logic_error&) {
        duplicateThrew = true;
    }
    TEST_CHECK(duplicateThrew);

    bool missingThrew = false;
    try {
        (void)registry.create(Kind::C);
    } catch (const std::out_of_range&) {
        missingThrew = true;
    }
    TEST_CHECK(missingThrew);

    // 编译期约束：下面的写法必须无法通过编译，因此只作为设计意图记录。
    // registry.registerType<NotDerived>(Kind::B);
    (void)sizeof(NotDerived);
}

} // namespace

int main() {
    try {
        testCreateAndVirtualDispatch();
        testVirtualDestructorThroughBasePointer();
        testErrors();
    } catch (const std::exception& e) {
        std::cerr << "[FAIL] unexpected exception: " << e.what() << '\n';
        return 2;
    }

    int result = 0;
    TEST_RUN(result);
    return result;
}
