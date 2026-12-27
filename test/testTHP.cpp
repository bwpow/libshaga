#include <gtest/gtest.h>

#if defined (OS_LINUX) && __has_include (<sys/prctl.h>)
	#include <sys/prctl.h>
#endif

#if defined (OS_LINUX) && defined (PR_SET_THP_DISABLE) && defined (PR_GET_THP_DISABLE)
TEST (ProcessTest, DisableTransparentHugePages)
{
	const int inherited {prctl (PR_GET_THP_DISABLE, 0UL, 0UL, 0UL, 0UL)};
	EXPECT_EXIT ({
		const int result {shaga::disable_thp ()};
		const int after {prctl (PR_GET_THP_DISABLE, 0UL, 0UL, 0UL, 0UL)};
		// Probe support independently, after observing the helper's effect.
		if (0 == prctl (PR_SET_THP_DISABLE, 1UL, 0UL, 0UL, 0UL)) {
			_Exit (((0 == result) && (1 == after)) ? 0 : 1);
		}
		const int error {errno};
		const bool unsupported {(EINVAL == error) || (ENOSYS == error) || (EOPNOTSUPP == error)};
		const int expected {(true == unsupported) ? 0 : error};
		_Exit (((expected == result) && (inherited == after)) ? 0 : 1);
	}, ::testing::ExitedWithCode (0), "");
	EXPECT_EQ (inherited, prctl (PR_GET_THP_DISABLE, 0UL, 0UL, 0UL, 0UL));
}
#else
TEST (ProcessTest, UnsupportedTransparentHugePages)
{
	EXPECT_EQ (0, shaga::disable_thp ());
}
#endif
