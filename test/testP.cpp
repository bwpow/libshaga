/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include <gtest/gtest.h>
#include <filesystem>

using namespace shaga;

namespace {
	std::string make_log_directory (void)
	{
		return fmt::format ("./test/.tmp_log_{}"sv, get_realtime_usec ());
	}

	void remove_log_directory (const std::string &directory)
	{
		std::error_code ec;
		std::filesystem::remove_all (directory, ec);
	}

	std::string find_log_file (const std::string &directory)
	{
		for (const std::filesystem::directory_entry &entry : std::filesystem::directory_iterator (directory)) {
			if (true == entry.is_regular_file ()) {
				return entry.path ().string ();
			}
		}
		return ""s;
	}
}

TEST (P, DebugConfigurationFailuresDoNotDeadlock)
{
	const std::string directory {make_log_directory ()};
	ASSERT_TRUE (std::filesystem::create_directory (directory));
	P::set_dir_log (COMMON_VECTOR {directory, directory + ".missing"s});
	P::set_name_log ("deadlock"sv);
	P::set_app_name ("test"sv);
	P::set_enabled (true);
	P::debug_set_enabled (true);
	P::debug_print ("before failed rescan"sv);

	const std::string log_file {find_log_file (directory)};
	ASSERT_FALSE (log_file.empty ());
	ASSERT_TRUE (std::filesystem::remove (log_file));
	ASSERT_TRUE (std::filesystem::remove (directory));
	EXPECT_THROW (P::rescan_available_directories (), CommonException);

	ASSERT_TRUE (std::filesystem::create_directory (directory));
	EXPECT_NO_THROW (P::rescan_available_directories ());
	P::debug_print ("after successful rescan"sv);

	P::set_name_log (""sv);
	EXPECT_THROW (P::set_enabled (true), CommonException);
	P::set_name_log ("deadlock"sv);
	P::debug_print ("after invalid enable"sv);

	P::debug_set_enabled (false);
	P::set_enabled (false);
	remove_log_directory (directory);
}

#ifdef SHAGA_THREADING
TEST (P, ConcurrentMessagesAreWrittenExactlyOnce)
{
	const std::string directory {make_log_directory ()};
	ASSERT_TRUE (std::filesystem::create_directory (directory));
	P::set_dir_log (directory);
	P::set_name_log ("concurrent"sv);
	P::set_app_name ("test"sv);
	P::set_enabled (true);

	constexpr size_t thread_count {6};
	constexpr size_t message_count {80};
	std::vector<std::thread> workers;
	for (size_t thread {0}; (thread < thread_count); ++thread) {
		workers.emplace_back ([thread]() {
			for (size_t message {0}; (message < message_count); ++message) {
				P::print ("COUNTED {} {}"sv, thread, message);
			}
		});
	}
	for (std::thread &worker : workers) {
		worker.join ();
	}
	P::set_enabled (false);

	const std::string log_file {find_log_file (directory)};
	ASSERT_FALSE (log_file.empty ());
	ShFile input (log_file, ShFile::mREAD);
	const std::string contents {input.read_whole_file ()};
	size_t count {0};
	size_t offset {0};
	while (true) {
		offset = contents.find ("COUNTED "sv, offset);
		if (std::string::npos == offset) {
			break;
		}
		++count;
		offset += 8;
	}
	EXPECT_EQ (thread_count * message_count, count);
	remove_log_directory (directory);
}
#endif // SHAGA_THREADING
