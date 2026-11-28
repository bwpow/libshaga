/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include <gtest/gtest.h>
#include <filesystem>
#ifndef OS_WIN
	#include <sys/stat.h>
	#include <fcntl.h>
	#include <dirent.h>
#endif // OS_WIN

using namespace shaga;

static_assert (noexcept (std::declval<const ShFile &> ().has_file_name ()));
static_assert (noexcept (std::declval<const ShFile &> ().get_file_descriptor ()));

namespace {
	std::string make_temp_path (void)
	{
		static uint64_t seq = 0;
		++seq;
		return fmt::format ("./test/.tmp_shfile_{}_{}.bin"sv, static_cast<uint64_t> (std::time (nullptr)), seq);
	}

	class TempFileGuard {
		private:
			std::string _path;

		public:
			explicit TempFileGuard (std::string path)
				: _path (path)
			{ }

			~TempFileGuard ()
			{
				try {
					if (FS::is_file (_path)) {
						::unlink (_path.c_str ());
					}
				}
				catch (...) { }
			}

			const std::string &path (void) const
			{
				return _path;
			}
	};

#ifndef OS_WIN
	size_t count_open_descriptors (void)
	{
		DIR *const dir = ::opendir ("/proc/self/fd");
		if (nullptr == dir) {
			throw std::runtime_error ("Unable to inspect open descriptors");
		}
		size_t count {0};
		while (nullptr != ::readdir (dir)) {
			++count;
		}
		::closedir (dir);
		return count;
	}
#endif
}

TEST (ShFile, WriteReadRoundtrip)
{
	TempFileGuard tmp (make_temp_path ());

	{
		ShFile out (tmp.path (), ShFile::mW);
		out.write ("hello world"sv);
	}

	{
		ShFile in (tmp.path (), ShFile::mREAD);
		const std::string data = in.read_whole_file ();
		EXPECT_EQ (data, "hello world"sv);
	}
}

TEST (ShFile, LockApiBasicSemantics)
{
	TempFileGuard tmp (make_temp_path ());

	ShFile f (tmp.path (), ShFile::mRW);
	EXPECT_NO_THROW (f.lock ());
	EXPECT_TRUE (f.try_lock ());
	EXPECT_NO_THROW (f.unlock ());
	EXPECT_NO_THROW (f.unlock ());
}

TEST (ShFile, LockApiRequiresOpen)
{
	ShFile f;
	EXPECT_THROW (f.lock (), CommonException);
	EXPECT_THROW (f.try_lock (), CommonException);
	EXPECT_NO_THROW (f.unlock ());
}

TEST (ShFile, SetFileMtime)
{
	TempFileGuard tmp (make_temp_path ());

	ShFile f (tmp.path (), ShFile::mRW);
	f.write ("x"sv);
	const time_t target = std::time (nullptr) - 3600;

	EXPECT_NO_THROW (f.set_file_mtime (target));
	const time_t got = f.get_file_mtime ();
	EXPECT_GE (got, target - 2);
	EXPECT_LE (got, target + 2);
}

TEST (ShFile, SetFileTimes)
{
	TempFileGuard tmp (make_temp_path ());

	ShFile f (tmp.path (), ShFile::mRW);
	f.write ("x"sv);
	const time_t atime = std::time (nullptr) - 7200;
	const time_t mtime = std::time (nullptr) - 1800;

	EXPECT_NO_THROW (f.set_file_times (atime, mtime));
	const time_t got_mtime = f.get_file_mtime ();
	EXPECT_GE (got_mtime, mtime - 2);
	EXPECT_LE (got_mtime, mtime + 2);
}

TEST (ShFile, RenameOnCloseAppliesMask)
{
	TempFileGuard tmp (make_temp_path ());
	TempFileGuard final (tmp.path () + ".final");

	{
		ShFile f;
		f.set_mask (ShFile::mask600);
		f.set_file_name (tmp.path (), ShFile::mWRITE | ShFile::mTRUNC);
		f.set_rename_on_close_file_name (final.path ());
		f.open ();
		f.write ("abc"sv);
	}

	ShFile chk (final.path (), ShFile::mREAD);
	const struct stat st = chk.get_stat ();
	EXPECT_EQ (st.st_mode & 0777, static_cast<mode_t> (0600));
}

#ifndef OS_WIN
TEST (ShFile, NewFileRespectsMaskEvenWithUmask)
{
	TempFileGuard tmp (make_temp_path ());

	const mode_t old_umask = ::umask (0022);
	try {
		{
			ShFile f;
			f.set_mask (ShFile::mask666);
			f.set_file_name (tmp.path (), ShFile::mWRITE | ShFile::mTRUNC);
			f.open ();
			f.write ("x"sv);
		}

		ShFile chk (tmp.path (), ShFile::mREAD);
		const struct stat st = chk.get_stat ();
		EXPECT_EQ (st.st_mode & 0777, static_cast<mode_t> (0666));
	}
	catch (...) {
		::umask (old_umask);
		throw;
	}
	::umask (old_umask);
}

#ifdef O_NOATIME
TEST (ShFile, ReadFallsBackWhenNoAtimeIsNotPermitted)
{
	ShFile input ("/etc/passwd"sv, ShFile::mREAD);
	EXPECT_FALSE (input.read_whole_file ().empty ());
}
#endif // O_NOATIME
#endif // OS_WIN

#ifndef OS_WIN
TEST (ShFile, CloseAlwaysReleasesDescriptorWhenCallbackThrows)
{
	TempFileGuard tmp (make_temp_path ());
	ShFile file (tmp.path (), ShFile::mW);
	const int fd = file.get_file_descriptor ();
	int close_callbacks {0};
	file.set_callback ([&close_callbacks](ShFile &, const ShFile::CallbackAction action) -> bool {
		if (ShFile::CallbackAction::CLOSE == action) {
			++close_callbacks;
			throw std::runtime_error ("injected close callback failure");
		}
		return true;
	});

	file.close ();
	EXPECT_EQ (1, close_callbacks);
	errno = 0;
	EXPECT_EQ (-1, ::fcntl (fd, F_GETFD));
	EXPECT_EQ (EBADF, errno);
	file.close ();
	EXPECT_EQ (1, close_callbacks);
}

TEST (ShFile, DestructorReleasesDescriptorWhenCallbackThrows)
{
	TempFileGuard tmp (make_temp_path ());
	int fd {-1};
	{
		auto file = std::make_unique<ShFile> (tmp.path (), ShFile::mW);
		fd = file->get_file_descriptor ();
		file->set_callback ([](ShFile &, const ShFile::CallbackAction action) -> bool {
			if (ShFile::CallbackAction::CLOSE == action) {
				throw std::runtime_error ("injected destructor callback failure");
			}
			return true;
		});
	}
	errno = 0;
	EXPECT_EQ (-1, ::fcntl (fd, F_GETFD));
	EXPECT_EQ (EBADF, errno);
}

TEST (ShFile, ReadJsonRewindsAndPreservesLogicalPosition)
{
	TempFileGuard tmp (make_temp_path ());
	const std::string json_text {R"({"answer":42})"};
	{
		ShFile out (tmp.path (), ShFile::mW);
		out.write (json_text);
	}

	ShFile file (tmp.path (), ShFile::mREAD);
	EXPECT_EQ ("{\""sv, file.read (2));
	const nlohmann::json parsed = file.read_json (true);
	EXPECT_EQ (42, parsed.at ("answer"));
	EXPECT_EQ (static_cast<off64_t> (json_text.size ()), file.tell ());

	file.seek (2);
	const off64_t before_error = file.tell ();
	EXPECT_THROW ((void) file.read_json (false), CommonException);
	EXPECT_EQ (before_error, file.tell ());
}

TEST (ShFile, ReadJsonFdopenAndParseFailuresDoNotLeakDescriptors)
{
	TempFileGuard write_only_path (make_temp_path ());
	ShFile write_only (write_only_path.path (), ShFile::mW);
	const size_t before_fdopen = count_open_descriptors ();
	EXPECT_THROW ((void) write_only.read_json (false), CommonException);
	EXPECT_EQ (before_fdopen, count_open_descriptors ());

	TempFileGuard invalid_path (make_temp_path ());
	{
		ShFile out (invalid_path.path (), ShFile::mW);
		out.write ("not-json"sv);
	}
	ShFile invalid (invalid_path.path (), ShFile::mREAD);
	const size_t before_parse = count_open_descriptors ();
	for (size_t i = 0; (i < 32); ++i) {
		EXPECT_THROW ((void) invalid.read_json (true), CommonException);
		EXPECT_EQ (0, invalid.tell ());
	}
	EXPECT_EQ (before_parse, count_open_descriptors ());
}

TEST (ShFile, OverwriteCallbackRunsBeforeTruncate)
{
	TempFileGuard tmp (make_temp_path ());
	{
		ShFile original (tmp.path (), ShFile::mW);
		original.write ("preserve"sv);
	}

	ShFile replacement;
	replacement.set_file_name (tmp.path (), ShFile::mW);
	replacement.set_callback ([](ShFile &, const ShFile::CallbackAction action) -> bool {
		return (ShFile::CallbackAction::OVERWRITE != action);
	});
	EXPECT_THROW (replacement.open (), CommonException);

	ShFile check (tmp.path (), ShFile::mREAD);
	EXPECT_EQ ("preserve"sv, check.read_whole_file ());
}

#ifdef OS_LINUX
TEST (ShFile, OverwriteCallbackDoesNotTruncateDevice)
{
	ShFile file {"/dev/null"sv, ShFile::mW, ShFile::mask600, false};
	file.set_callback ([](ShFile &, const ShFile::CallbackAction) -> bool {
		return true;
	});
	EXPECT_NO_THROW (file.open ());
	EXPECT_NO_THROW (file.write ("discard"sv));
	EXPECT_NO_THROW (file.close ());
}
#endif // OS_LINUX

TEST (ShFile, FailedRenameRetainsUnownedStage)
{
	TempFileGuard stage {make_temp_path ()};
	const std::string destination {stage.path () + ".dir"s};
	ASSERT_EQ (0, ::mkdir (destination.c_str (), 0700));
	{
		ShFile file {stage.path (), ShFile::mW};
		file.set_rename_on_close_file_name (destination);
		file.write ("recover"sv);
		EXPECT_THROW (file.close (), CommonException);
	}
	EXPECT_TRUE (FS::is_file (stage.path ()));
	EXPECT_EQ (0, ::rmdir (destination.c_str ()));
}

TEST (ShFile, FailedRenameCleansOwnedStageOnDestruct)
{
	TempFileGuard stage {make_temp_path ()};
	const std::string destination {stage.path () + ".dir"s};
	ASSERT_EQ (0, ::mkdir (destination.c_str (), 0700));
	{
		ShFile file {stage.path (), ShFile::mW};
		file.set_rename_on_close_file_name (destination);
		file.set_unlink_on_destruct (true);
		file.write ("discard"sv);
		EXPECT_THROW (file.close (), CommonException);
		EXPECT_TRUE (FS::is_file (stage.path ()));
	}
	EXPECT_FALSE (FS::is_file (stage.path ()));
	EXPECT_EQ (0, ::rmdir (destination.c_str ()));
}

TEST (ShFile, OpenCallbackFailureClosesWithoutPublishingAndAllowsReuse)
{
	TempFileGuard stage {make_temp_path ()};
	TempFileGuard final {stage.path () + ".final"s};
	{
		ShFile original {stage.path (), ShFile::mW};
		original.write ("existing"sv);
	}

	ShFile file {};
	int failed_fd {-1};
	file.set_file_name (stage.path (), ShFile::mRW);
	file.set_rename_on_close_file_name (final.path ());
	file.set_callback ([&failed_fd](ShFile &callback_file, const ShFile::CallbackAction action) -> bool {
		if (ShFile::CallbackAction::OPEN == action) {
			failed_fd = callback_file.get_file_descriptor ();
			throw std::runtime_error {"injected open callback failure"};
		}
		return true;
	});
	EXPECT_THROW (file.open (), std::runtime_error);
	EXPECT_FALSE (file.is_opened ());
	errno = 0;
	EXPECT_EQ (-1, ::fcntl (failed_fd, F_GETFD));
	EXPECT_EQ (EBADF, errno);
	EXPECT_NO_THROW (file.close ());
	EXPECT_FALSE (FS::is_file (final.path ()));
	{
		ShFile check {stage.path (), ShFile::mREAD};
		EXPECT_EQ ("existing"sv, check.read_whole_file ());
	}

	file.unset_callback ();
	file.set_mode (ShFile::mW);
	EXPECT_NO_THROW (file.open ());
	file.write ("reused"sv);
	EXPECT_NO_THROW (file.close ());
	ShFile check {final.path (), ShFile::mREAD};
	EXPECT_EQ ("reused"sv, check.read_whole_file ());
}

TEST (ShFile, OpenCallbackFailureDestructorDoesNotPublish)
{
	TempFileGuard stage {make_temp_path ()};
	TempFileGuard final {stage.path () + ".final"s};
	{
		ShFile original {stage.path (), ShFile::mW};
		original.write ("existing"sv);
	}
	{
		ShFile file {};
		file.set_file_name (stage.path (), ShFile::mRW);
		file.set_rename_on_close_file_name (final.path ());
		file.set_callback ([](ShFile &, const ShFile::CallbackAction action) -> bool {
			if (ShFile::CallbackAction::OPEN == action) {
				throw std::runtime_error {"injected open callback failure"};
			}
			return true;
		});
		EXPECT_THROW (file.open (), std::runtime_error);
	}
	EXPECT_FALSE (FS::is_file (final.path ()));
	ShFile check {stage.path (), ShFile::mREAD};
	EXPECT_EQ ("existing"sv, check.read_whole_file ());
}

TEST (ShFile, FailedExclusiveOpenNeverUnlinksExistingPath)
{
	TempFileGuard tmp (make_temp_path ());
	{
		ShFile original (tmp.path (), ShFile::mW);
		original.write ("owner"sv);
	}

	{
		ShFile contender;
		contender.set_file_name (tmp.path (), ShFile::mBRANDNEW);
		contender.set_unlink_on_destruct (true);
		EXPECT_THROW (contender.open (), CommonException);
	}

	ShFile check (tmp.path (), ShFile::mREAD);
	EXPECT_EQ ("owner"sv, check.read_whole_file ());
}

TEST (ShFile, UnlinkOnDestructRemovesSuccessfullyOpenedPath)
{
	TempFileGuard tmp (make_temp_path ());
	int unlink_callbacks {0};
	{
		ShFile file (tmp.path (), ShFile::mW);
		file.set_callback ([&unlink_callbacks](ShFile &, const ShFile::CallbackAction action) -> bool {
			if (ShFile::CallbackAction::UNLINK == action) {
				++unlink_callbacks;
			}
			return true;
		});
		file.set_unlink_on_destruct (true);
		file.write ("temporary"sv);
	}
	EXPECT_EQ (1, unlink_callbacks);
	EXPECT_FALSE (FS::is_file (tmp.path ()));
}

TEST (ShFile, DestructorDoesNotUnlinkReusedPath)
{
	TempFileGuard tmp (make_temp_path ());
	{
		ShFile first (tmp.path (), ShFile::mW);
		first.write ("first"sv);
		first.set_unlink_on_destruct (true);

		ASSERT_EQ (0, ::unlink (tmp.path ().c_str ()));
		ShFile second (tmp.path (), ShFile::mW);
		second.write ("second"sv);
		second.close ();
	}

	ShFile check (tmp.path (), ShFile::mREAD);
	EXPECT_EQ ("second"sv, check.read_whole_file ());
}

TEST (ShFile, DanglingSymlinkCreationAndTouchPreserveLink)
{
	TempFileGuard target (make_temp_path ());
	const std::string link {target.path () + ".link"s};
	const std::string absolute_target {std::filesystem::absolute (target.path ()).string ()};
	ASSERT_EQ (0, ::symlink (absolute_target.c_str (), link.c_str ()));

	{
		ShFile file (link, ShFile::mW, ShFile::mask600);
		file.write ("through-link"sv);
	}
	struct stat lst {};
	ASSERT_EQ (0, ::lstat (link.c_str (), &lst));
	EXPECT_TRUE (S_ISLNK (lst.st_mode));
	struct stat st {};
	ASSERT_EQ (0, ::stat (target.path ().c_str (), &st));
	EXPECT_EQ (static_cast<mode_t> (0600), st.st_mode & 0777);

	ASSERT_EQ (0, ::unlink (target.path ().c_str ()));
	ShFile touch_file {link, ShFile::mREAD, ShFile::mask644, false};
	EXPECT_NO_THROW (touch_file.touch ());
	ASSERT_EQ (0, ::stat (target.path ().c_str (), &st));
	EXPECT_EQ (static_cast<mode_t> (0644), st.st_mode & 0777);
	EXPECT_EQ (0, ::unlink (link.c_str ()));
}

TEST (ShFile, TouchPreservesFifoAndAppliesCreationMask)
{
	TempFileGuard created (make_temp_path ());
	const mode_t old_umask {::umask (0077)};
	ShFile touch_file {created.path (), ShFile::mREAD, ShFile::mask666, false};
	EXPECT_NO_THROW (touch_file.touch ());
	::umask (old_umask);
	struct stat st {};
	ASSERT_EQ (0, ::stat (created.path ().c_str (), &st));
	EXPECT_EQ (static_cast<mode_t> (0666), st.st_mode & 0777);

	const std::string fifo {make_temp_path () + ".fifo"s};
	ASSERT_EQ (0, ::mkfifo (fifo.c_str (), 0600));
	ShFile fifo_file {fifo, ShFile::mREAD, ShFile::mask644, false};
	EXPECT_THROW (fifo_file.touch (), CommonException);
	ASSERT_EQ (0, ::lstat (fifo.c_str (), &st));
	EXPECT_TRUE (S_ISFIFO (st.st_mode));
	EXPECT_EQ (0, ::unlink (fifo.c_str ()));
}

TEST (ShFile, RenameFailureIsReportedAndStageIsRecoverable)
{
	TempFileGuard stage (make_temp_path ());
	const std::string final {stage.path () + ".missing/final"s};
	{
		ShFile file;
		file.set_file_name (stage.path (), ShFile::mW);
		file.set_rename_on_close_file_name (final);
		file.open ();
		file.write ("recover"sv);
		EXPECT_THROW (file.close (), CommonException);
		EXPECT_EQ (final, file.get_rename_on_close_file_name<std::string> ());
	}
	EXPECT_TRUE (FS::is_file (stage.path ()));
}

TEST (ShFile, CloseGuardSuppressesPublicationDuringUnwind)
{
	TempFileGuard stage (make_temp_path ());
	TempFileGuard final (stage.path () + ".final"s);
	try {
		ShFile file;
		file.set_file_name (stage.path (), ShFile::mW);
		file.set_rename_on_close_file_name (final.path ());
		file.open ();
		auto guard = file.get_close_guard ();
		file.write ("unfinished"sv);
		throw std::runtime_error ("abort");
	}
	catch (const std::runtime_error &) { }

	EXPECT_TRUE (FS::is_file (stage.path ()));
	EXPECT_FALSE (FS::is_file (final.path ()));
}

TEST (ShFile, FormattingFailureCanBeReusedWithoutLosingTarget)
{
	TempFileGuard stage (make_temp_path ());
	TempFileGuard final (stage.path () + ".final"s);
	ShFile file;
	file.set_file_name (stage.path (), ShFile::mW);
	file.set_rename_on_close_file_name (final.path ());
	file.open ();
	EXPECT_THROW (file.print ("{"sv, 1), std::exception);
	EXPECT_THROW (file.close (), CommonException);
	EXPECT_EQ (final.path (), file.get_rename_on_close_file_name<std::string> ());
	EXPECT_FALSE (FS::is_file (final.path ()));

	file.open ();
	file.write ("valid"sv);
	EXPECT_NO_THROW (file.close ());
	ShFile check (final.path (), ShFile::mREAD);
	EXPECT_EQ ("valid"sv, check.read_whole_file ());
}

TEST (ShFile, DumpCallbackFailurePreventsPublication)
{
	TempFileGuard stage (make_temp_path ());
	TempFileGuard final (stage.path () + ".final"s);
	ShFile file;
	file.set_file_name (stage.path (), ShFile::mW);
	file.set_rename_on_close_file_name (final.path ());
	file.open ();
	EXPECT_THROW (file.dump_in_c_format ("bytes"sv, 2, [](const size_t position) -> std::string {
		if (1 == position) {
			throw std::runtime_error ("callback failure"s);
		}
		return "0x00"s;
	}), std::runtime_error);
	EXPECT_THROW (file.close (), CommonException);
	EXPECT_FALSE (FS::is_file (final.path ()));
}

TEST (ShFile, CloseAndRenameCallbacksAreBestEffort)
{
	TempFileGuard stage (make_temp_path ());
	TempFileGuard final (stage.path () + ".final"s);
	ShFile file;
	file.set_file_name (stage.path (), ShFile::mW);
	file.set_rename_on_close_file_name (final.path ());
	file.set_callback ([](ShFile &callback_file, const ShFile::CallbackAction action) -> bool {
		if (ShFile::CallbackAction::CLOSE == action) {
			EXPECT_GE (callback_file.get_file_descriptor (), 0);
			throw std::runtime_error ("close notification"s);
		}
		if (ShFile::CallbackAction::RENAME == action) {
			throw std::runtime_error ("rename notification"s);
		}
		return true;
	});
	file.open ();
	file.write ("committed"sv);
	EXPECT_NO_THROW (file.close ());
	EXPECT_TRUE (FS::is_file (final.path ()));
}

TEST (ShFile, ExplicitCloseFailureKeepsOldDestination)
{
	TempFileGuard stage (make_temp_path ());
	TempFileGuard final (stage.path () + ".final"s);
	{
		ShFile old (final.path (), ShFile::mW);
		old.write ("old"sv);
	}
	ShFile file;
	file.set_file_name (stage.path (), ShFile::mW);
	file.set_rename_on_close_file_name (final.path ());
	file.open ();
	file.write ("new"sv);
	ASSERT_EQ (0, ::close (file.get_file_descriptor ()));
	EXPECT_THROW (file.close (), CommonException);

	ShFile check (final.path (), ShFile::mREAD);
	EXPECT_EQ ("old"sv, check.read_whole_file ());
}
#endif // OS_WIN
