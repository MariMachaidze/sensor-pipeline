#include <gtest/gtest.h>

#include <memory>
#include <type_traits>
#include <utility>

#include "robot/unique_ptr.hpp"

// An object that counts how many of it are alive, so the tests can prove nothing leaks.
struct Tracked {
    static inline int alive = 0;
    int value;
    explicit Tracked(int v) : value(v) { ++alive; }
    ~Tracked() { --alive; }
};

// Every test below runs twice: once with std::unique_ptr, once with our UniquePtr.
// Both must behave the same.
template <typename Ptr>
class OwnerTest : public ::testing::Test {
protected:
    void SetUp() override { Tracked::alive = 0; }
    void TearDown() override { EXPECT_EQ(Tracked::alive, 0) << "an object leaked"; }
};
using BothPointers = ::testing::Types<std::unique_ptr<Tracked>, robot::UniquePtr<Tracked>>;
TYPED_TEST_SUITE(OwnerTest, BothPointers);

TYPED_TEST(OwnerTest, DeletesWhenScopeEnds) {
    {
        TypeParam p(new Tracked(1));
        EXPECT_EQ(Tracked::alive, 1);
    }
    EXPECT_EQ(Tracked::alive, 0);
}

TYPED_TEST(OwnerTest, DefaultOwnsNothing) {
    TypeParam p;
    EXPECT_FALSE(p);
    EXPECT_EQ(p.get(), nullptr);
}

TYPED_TEST(OwnerTest, StarAndArrowReachTheObject) {
    TypeParam p(new Tracked(42));
    EXPECT_EQ((*p).value, 42);
    EXPECT_EQ(p->value, 42);
}

TYPED_TEST(OwnerTest, MoveLeavesSourceEmpty) {  // prediction 4
    TypeParam a(new Tracked(1));
    TypeParam b = std::move(a);
    EXPECT_FALSE(a);  // a owns nothing now
    EXPECT_TRUE(b);
    EXPECT_EQ(b->value, 1);
    EXPECT_EQ(Tracked::alive, 1);  // still ONE object, not two
}

TYPED_TEST(OwnerTest, MoveAssignDeletesWhatTargetHad) {
    TypeParam a(new Tracked(1));
    TypeParam b(new Tracked(2));
    b = std::move(a);  // b's old object (2) must be deleted
    EXPECT_EQ(Tracked::alive, 1);
    EXPECT_EQ(b->value, 1);
}

TYPED_TEST(OwnerTest, ResetDeletesTheOldObject) {  // prediction 2
    TypeParam p(new Tracked(1));
    p.reset(new Tracked(2));
    EXPECT_EQ(Tracked::alive, 1);  // object 1 is gone
    EXPECT_EQ(p->value, 2);
    p.reset();  // reset with nothing = delete and own nothing
    EXPECT_FALSE(p);
    EXPECT_EQ(Tracked::alive, 0);
}

TYPED_TEST(OwnerTest, ReleaseGivesUpWithoutDeleting) {
    TypeParam p(new Tracked(1));
    Tracked* raw = p.release();
    EXPECT_FALSE(p);
    EXPECT_EQ(Tracked::alive, 1);  // still alive: nobody deleted it
    delete raw;                    // now it's our job
}

TEST(UniquePtr, MakeUniquePassesArgumentsThrough) {
    Tracked::alive = 0;
    {
        auto p = robot::make_unique<Tracked>(7);
        EXPECT_EQ(p->value, 7);
    }
    EXPECT_EQ(Tracked::alive, 0);
}

// Checked by the compiler, not at run time.
static_assert(!std::is_copy_constructible_v<robot::UniquePtr<Tracked>>);
static_assert(std::is_nothrow_move_constructible_v<robot::UniquePtr<Tracked>>);
static_assert(sizeof(robot::UniquePtr<Tracked>) == sizeof(Tracked*));  // prediction 1
static_assert(sizeof(std::unique_ptr<Tracked>) == sizeof(Tracked*));
