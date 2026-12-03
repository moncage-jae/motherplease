#include "Misc/AutomationTest.h"
#include "Subsystem/MPGameProgressSubsystem.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FMPChapterUnlockTest, "Kuma.Progress.ChapterUnlock",
	EAutomationTestFlags::ApplicationContextMask | EAutomationTestFlags::ProductFilter)

bool FMPChapterUnlockTest::RunTest(const FString& Parameters)
{
	using Progress = UMPGameProgressSubsystem;

	TestTrue(TEXT("First run: chapter 1 open"), Progress::CanOpenChapter(0, 0, 4));
	TestFalse(TEXT("First run: chapter 2 locked"), Progress::CanOpenChapter(1, 0, 4));
	TestTrue(TEXT("Chapter 1 cleared: chapter 1 replayable"), Progress::CanOpenChapter(0, 1, 4));
	TestTrue(TEXT("Chapter 1 cleared: chapter 2 open"), Progress::CanOpenChapter(1, 1, 4));
	TestFalse(TEXT("Chapter 1 cleared: chapter 3 locked"), Progress::CanOpenChapter(2, 1, 4));
	TestFalse(TEXT("No data for chapter 2"), Progress::CanOpenChapter(1, 1, 1));
	TestFalse(TEXT("Negative index"), Progress::CanOpenChapter(INDEX_NONE, 0, 4));
	return true;
}

#endif
