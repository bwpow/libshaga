/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include <gtest/gtest.h>
#include <filesystem>
#ifndef OS_WIN
	#include <sys/stat.h>
	#include <unistd.h>
#endif // OS_WIN
#ifdef OS_LINUX
	#include <endian.h>
	#include <linux/posix_acl.h>
	#include <linux/posix_acl_xattr.h>
	#include <sys/xattr.h>
#endif // OS_LINUX

using namespace shaga;

static_assert (std::is_nothrow_move_constructible<INI>::value);
static_assert (std::is_nothrow_move_assignable<INI>::value);

namespace {
	std::string make_temp_ini_path (void)
	{
		static uint64_t seq = 0;
		++seq;
		return fmt::format ("./test/.tmp_ini_{}_{}"sv, static_cast<uint64_t> (std::time (nullptr)), seq);
	}

	class TempIniFile {
		private:
			std::string _path;

		public:
			explicit TempIniFile (std::string path)
				: _path (std::move (path))
			{ }

			~TempIniFile ()
			{
				std::error_code ec {};
				std::filesystem::remove (_path, ec);
			}

			const std::string &path (void) const
			{
				return _path;
			}
	};

	class TempIniDirectory {
		private:
			std::string _path;

		public:
			explicit TempIniDirectory (std::string path) :
				_path (std::move (path))
			{ }

			~TempIniDirectory ()
			{
				std::error_code ec;
				std::filesystem::remove_all (_path, ec);
			}

			const std::string &path (void) const
			{
				return _path;
			}
	};

	#ifdef OS_LINUX
	struct AclEntry {
		uint16_t tag {0};
		uint16_t permissions {0};
		uint32_t id {static_cast<uint32_t> (ACL_UNDEFINED_ID)};
	};

	std::string make_posix_acl_xattr (const std::initializer_list<AclEntry> entries)
	{
		std::string value {std::string (sizeof (posix_acl_xattr_header) + (entries.size () * sizeof (posix_acl_xattr_entry)), '\0')};
		posix_acl_xattr_header header {};
		header.a_version = htole32 (POSIX_ACL_XATTR_VERSION);
		::memcpy (value.data (), &header, sizeof (header));
		size_t offset {sizeof (header)};
		for (const AclEntry &source : entries) {
			posix_acl_xattr_entry entry {};
			entry.e_tag = htole16 (source.tag);
			entry.e_perm = htole16 (source.permissions);
			entry.e_id = htole32 (source.id);
			::memcpy (value.data () + offset, &entry, sizeof (entry));
			offset += sizeof (entry);
		}
		return value;
	}

	std::optional<std::string> read_access_acl_xattr (const std::string &path)
	{
		const ssize_t size {::getxattr (path.c_str (), "system.posix_acl_access", nullptr, 0)};
		if (0 > size) {
			return std::nullopt;
		}
		std::string value {std::string (static_cast<size_t> (size), '\0')};
		const ssize_t read_size {::getxattr (path.c_str (), "system.posix_acl_access", value.data (), value.size ())};
		if (0 > read_size) {
			return std::nullopt;
		}
		value.resize (static_cast<size_t> (read_size));
		return value;
	}

	bool acl_unavailable_errno (const int error) noexcept
	{
		if ((ENOTSUP == error) || (EPERM == error) || (EINVAL == error)) {
			return true;
		}
		#if EOPNOTSUPP != ENOTSUP
			if (EOPNOTSUPP == error) {
				return true;
			}
		#endif
		return false;
	}
	#endif // OS_LINUX
}

TEST (INI, load_buffer_basic)
{
	INI ini;

	const std::string buf =
		"[main]\n"
		"name=alpha\n"
		"count=42\n"
		"flag=1\n"
		"\n"
		"[other]\n"
		"list[]=a\n"
		"list[]=b\n"
		"list[]=c\n";

	EXPECT_NO_THROW (ini.load_buffer (buf, false, false));
	EXPECT_EQ (ini.get_string ("main", "name", ""sv), "alpha"sv);
	EXPECT_EQ (ini.get_uint32 ("main", "count", 0), 42u);
	EXPECT_EQ (ini.get_bool ("main", "flag", false), true);

	auto lst = ini.get_list ("other", "list");
	EXPECT_EQ (lst.size (), 3u);
	EXPECT_EQ (lst.front (), "a");
	EXPECT_EQ (lst.back (), "c");
}

TEST (INI, get_optional)
{
	INI ini;
	ini.set_string ("main", "val", "123"sv, false);
	ini.set_string ("main", "bad", "nope"sv, false);

	auto val = ini.get_uint32_optional ("main", "val");
	auto bad = ini.get_uint32_optional ("main", "bad");
	auto missing = ini.get_uint32_optional ("main", "missing");

	EXPECT_TRUE (val.has_value ());
	EXPECT_EQ (val.value (), 123u);
	EXPECT_FALSE (bad.has_value ());
	EXPECT_FALSE (missing.has_value ());
}

TEST (INI, integer_requires_digit)
{
	INI ini {};
	for (const auto input : {""sv, "   "sv, "+"sv, "-"sv, "'''"sv}) {
		ini.set_string ("main", "count", input, false);
		EXPECT_THROW (ini.get_int32 ("main", "count", 42), CommonException);
		EXPECT_FALSE (ini.get_uint32_optional ("main", "count").has_value ());
	}
	ini.set_string ("main", "count", "1'234"sv, false);
	EXPECT_EQ (1234, ini.get_int32 ("main", "count", 42));
}

TEST (INI, get_string_optional)
{
	INI ini;
	ini.set_string ("main", "name", "beta"sv, false);

	auto val = ini.get_string_optional ("main", "name");
	auto missing = ini.get_string_optional ("main", "missing");

	EXPECT_TRUE (val.has_value ());
	EXPECT_EQ (val.value (), "beta"sv);
	EXPECT_FALSE (missing.has_value ());
}

TEST (INI, vector_list_sizes)
{
	INI ini;
	ini.set_string ("sec", "a", "1"sv, false);
	ini.set_string ("sec", "b", "2"sv, false);
	ini.set_string ("sec", "b", "3"sv, true);

	EXPECT_EQ (ini.get_list_size ("sec", "a"), 1u);
	EXPECT_EQ (ini.get_list_size ("sec", "b"), 2u);
	EXPECT_EQ (ini.get_vector_size ("sec", "b"), 2u);

	auto vec = ini.get_vector ("sec", "b");
	EXPECT_EQ (vec.size (), 2u);
	EXPECT_EQ (vec[0], "2");
	EXPECT_EQ (vec[1], "3");
}

TEST (INI, save_roundtrip)
{
	INI ini;
	ini.set_string ("main", "x", "100"sv, false);
	ini.set_string ("main", "y", "200"sv, false);
	ini.set_string ("list", "v", "a"sv, true);
	ini.set_string ("list", "v", "b"sv, true);

	const std::string out = ini.save_to_buffer ();

	INI restored;
	EXPECT_NO_THROW (restored.load_buffer (out, false, false));
	EXPECT_EQ (restored.get_uint32 ("main", "x", 0), 100u);
	EXPECT_EQ (restored.get_uint32 ("main", "y", 0), 200u);

	auto lst = restored.get_list ("list", "v");
	EXPECT_EQ (lst.size (), 2u);
	EXPECT_EQ (lst.front (), "a");
	EXPECT_EQ (lst.back (), "b");
}

TEST (INI, constructor_ignore_broken_lines)
{
	TempIniFile tmp (make_temp_ini_path ());

	{
		ShFile out (tmp.path (), ShFile::mW);
		out.write ("[main]\n"sv);
		out.write ("valid=ok\n"sv);
		out.write ("broken_line\n"sv);
		out.write ("next=42\n"sv);
	}

	EXPECT_THROW ((INI (tmp.path (), false, false)), CommonException);

	INI ini;
	EXPECT_NO_THROW ((ini = INI (tmp.path (), false, true)));
	EXPECT_EQ (ini.get_string ("main", "valid", ""sv), "ok"sv);
	EXPECT_EQ (ini.get_uint32 ("main", "next", 0), 42u);
}

TEST (INI, load_buffer_ignore_broken_lines)
{
	const std::string buf =
		"[main]\n"
		"ok=one\n"
		"broken_line\n"
		"ok2=two\n";

	INI ini;
	EXPECT_THROW (ini.load_buffer (buf, false, false, false), CommonException);

	EXPECT_NO_THROW (ini.load_buffer (buf, false, false, true));
	EXPECT_EQ (ini.get_string ("main", "ok", ""sv), "one"sv);
	EXPECT_EQ (ini.get_string ("main", "ok2", ""sv), "two"sv);

	EXPECT_THROW (ini.load_buffer (buf, false, false), CommonException);
}

#ifndef OS_WIN
TEST (INI, missing_require_restores_parent_directory)
{
	TempIniDirectory dir {make_temp_ini_path ()};
	ASSERT_TRUE (std::filesystem::create_directory (dir.path ()));
	const std::string parent {dir.path () + "/parent.ini"};
	{
		ShFile out {parent, ShFile::mW};
		out.write ("@require=missing/file.ini\n@include=child.ini\n"sv);
	}
	{
		ShFile out {dir.path () + "/child.ini", ShFile::mW};
		out.write ("[main]\nvalue=42\n"sv);
	}

	INI ini {};
	EXPECT_THROW (ini.load_file (parent, false, true, false), CommonException);
	ASSERT_NO_THROW (ini.load_file (parent, false, true, true));
	EXPECT_EQ (42U, ini.get_uint32 ("main", "value", 0));
}
#endif // OS_WIN

TEST (INI, load_file_ignore_broken_lines)
{
	TempIniFile tmp (make_temp_ini_path ());

	{
		ShFile out (tmp.path (), ShFile::mW);
		out.write ("[main]\n"sv);
		out.write ("a=1\n"sv);
		out.write ("broken_line\n"sv);
		out.write ("b=2\n"sv);
	}

	INI ini;
	EXPECT_THROW (ini.load_file (tmp.path (), false, false, false), CommonException);

	EXPECT_NO_THROW (ini.load_file (tmp.path (), false, false, true));
	EXPECT_EQ (ini.get_uint32 ("main", "a", 0), 1u);
	EXPECT_EQ (ini.get_uint32 ("main", "b", 0), 2u);

	EXPECT_THROW (ini.load_file (tmp.path (), false, false), CommonException);
}

TEST (INI, save_to_json_shape)
{
	INI ini;
	ini.set_string ("main", "name", "alpha"sv, false);
	ini.set_string ("main", "list", "x"sv, false);
	ini.set_string ("main", "list", "y"sv, true);

	nlohmann::json out;
	EXPECT_NO_THROW (ini.save_to_json (out));

	ASSERT_TRUE (out.is_object ());
	ASSERT_TRUE (out.contains ("main"));
	ASSERT_TRUE (out["main"].is_object ());
	ASSERT_TRUE (out["main"].contains ("name"));
	ASSERT_TRUE (out["main"].contains ("list"));

	EXPECT_TRUE (out["main"]["name"].is_string ());
	EXPECT_EQ (out["main"]["name"].get<std::string> (), "alpha");

	EXPECT_TRUE (out["main"]["list"].is_array ());
	ASSERT_EQ (out["main"]["list"].size (), 2u);
	EXPECT_EQ (out["main"]["list"][0].get<std::string> (), "x");
	EXPECT_EQ (out["main"]["list"][1].get<std::string> (), "y");

	const nlohmann::json out2 = ini.save_to_json ();
	EXPECT_EQ (out2.dump (), out.dump ());
}

TEST (INI, save_to_json_type_inference_disabled)
{
	INI ini;
	ini.set_string ("main", "boolean", "true"sv, false);
	ini.set_string ("main", "number", "42"sv, false);
	ini.set_string ("main", "null", "null"sv, false);
	ini.set_string ("main", "object", R"({"key":1})"sv, false);
	ini.set_string ("main", "list", "1"sv, true);
	ini.set_string ("main", "list", "false"sv, true);

	const nlohmann::json default_out = ini.save_to_json ();
	const nlohmann::json false_out = ini.save_to_json (false);
	nlohmann::json overload_out;
	ini.save_to_json (overload_out, false);

	EXPECT_EQ (default_out, false_out);
	EXPECT_EQ (default_out, overload_out);
	EXPECT_TRUE (default_out["main"]["boolean"].is_string ());
	EXPECT_TRUE (default_out["main"]["number"].is_string ());
	EXPECT_TRUE (default_out["main"]["null"].is_string ());
	EXPECT_TRUE (default_out["main"]["object"].is_string ());
	ASSERT_TRUE (default_out["main"]["list"].is_array ());
	EXPECT_TRUE (default_out["main"]["list"][0].is_string ());
	EXPECT_TRUE (default_out["main"]["list"][1].is_string ());
}

TEST (INI, save_to_json_type_inference_enabled)
{
	INI ini;
	ini.set_string ("types", "true", "true"sv, false);
	ini.set_string ("types", "false", "false"sv, false);
	ini.set_string ("types", "null", "null"sv, false);
	ini.set_string ("types", "signed", "-9223372036854775808"sv, false);
	ini.set_string ("types", "unsigned", "18446744073709551615"sv, false);
	ini.set_string ("types", "float", "-1.25e+3"sv, false);
	ini.set_string ("types", "array", R"([1,true,null,"x"])"sv, false);
	ini.set_string ("types", "object", R"({"number":2,"boolean":false})"sv, false);
	ini.set_string ("types", "quoted", R"("text")"sv, false);
	ini.set_string ("types", "whitespace", "  42 \t"sv, false);

	const nlohmann::json out = ini.save_to_json (true);

	EXPECT_EQ (out["types"]["true"], true);
	EXPECT_EQ (out["types"]["false"], false);
	EXPECT_TRUE (out["types"]["null"].is_null ());
	EXPECT_TRUE (out["types"]["signed"].is_number_integer ());
	EXPECT_EQ (out["types"]["signed"].get<int64_t> (), std::numeric_limits<int64_t>::min ());
	EXPECT_TRUE (out["types"]["unsigned"].is_number_unsigned ());
	EXPECT_EQ (out["types"]["unsigned"].get<uint64_t> (), std::numeric_limits<uint64_t>::max ());
	EXPECT_TRUE (out["types"]["float"].is_number_float ());
	EXPECT_DOUBLE_EQ (out["types"]["float"].get<double> (), -1250.0);
	EXPECT_EQ (out["types"]["array"], nlohmann::json::parse (R"([1,true,null,"x"])"));
	EXPECT_EQ (out["types"]["object"], nlohmann::json::parse (R"({"number":2,"boolean":false})"));
	EXPECT_EQ (out["types"]["quoted"], "text");
	EXPECT_EQ (out["types"]["whitespace"], 42);
}

TEST (INI, save_to_json_type_inference_fallbacks_and_repeated_values)
{
	INI ini;
	ini.set_string ("fallback", "empty", ""sv, false);
	ini.set_string ("fallback", "leading_zero", "01"sv, false);
	ini.set_string ("fallback", "trailing", "42 trailing"sv, false);
	ini.set_string ("fallback", "above_unsigned", "18446744073709551616"sv, false);
	ini.set_string ("fallback", "invalid_array", "[1,]"sv, false);
	ini.set_string ("fallback", "repeated", "true"sv, true);
	ini.set_string ("fallback", "repeated", "01"sv, true);
	ini.set_string ("fallback", "repeated", R"({"x":1})"sv, true);

	nlohmann::json out;
	ini.save_to_json (out, true);

	EXPECT_EQ (out["fallback"]["empty"], "");
	EXPECT_EQ (out["fallback"]["leading_zero"], "01");
	EXPECT_EQ (out["fallback"]["trailing"], "42 trailing");
	EXPECT_TRUE (out["fallback"]["above_unsigned"].is_number_float ());
	EXPECT_EQ (out["fallback"]["invalid_array"], "[1,]");
	ASSERT_TRUE (out["fallback"]["repeated"].is_array ());
	ASSERT_EQ (out["fallback"]["repeated"].size (), 3u);
	EXPECT_EQ (out["fallback"]["repeated"][0], true);
	EXPECT_EQ (out["fallback"]["repeated"][1], "01");
	EXPECT_EQ (out["fallback"]["repeated"][2], nlohmann::json::parse (R"({"x":1})"));
}

TEST (INI, array_bracket_single_entry_preserved)
{
	const std::string buf =
		"[sys101]\n"
		"hwid[]=DD110001\n";

	INI ini;
	ini.load_buffer (buf, false, false);

	const std::string out = ini.save_to_buffer ();
	EXPECT_NE (out.find ("hwid[]=DD110001"), std::string::npos);
	EXPECT_EQ (out.find ("hwid=DD110001"), std::string::npos);
}

TEST (INI, array_bracket_multiple_entries)
{
	const std::string buf =
		"[sys1]\n"
		"hwid[]=C6110002\n"
		"hwid[]=C6110029\n"
		"hwid[]=C6110001\n";

	INI ini;
	ini.load_buffer (buf, false, false);

	const std::string out = ini.save_to_buffer ();
	EXPECT_NE (out.find ("hwid[]=C6110002"), std::string::npos);
	EXPECT_NE (out.find ("hwid[]=C6110029"), std::string::npos);
	EXPECT_NE (out.find ("hwid[]=C6110001"), std::string::npos);
	EXPECT_EQ (out.find ("hwid=C6110002"), std::string::npos);
}

TEST (INI, plain_single_entry_no_brackets)
{
	const std::string buf =
		"[main]\n"
		"name=alpha\n";

	INI ini;
	ini.load_buffer (buf, false, false);

	const std::string out = ini.save_to_buffer ();
	EXPECT_NE (out.find ("name=alpha"), std::string::npos);
	EXPECT_EQ (out.find ("name[]=alpha"), std::string::npos);
}

TEST (INI, set_string_append_marks_array)
{
	INI ini;
	ini.set_string ("sec", "item", "only_value"sv, true);

	const std::string out = ini.save_to_buffer ();
	EXPECT_NE (out.find ("item[]=only_value"), std::string::npos);
	EXPECT_EQ (out.find ("item=only_value"), std::string::npos);
}

TEST (INI, set_string_no_append_no_brackets)
{
	INI ini;
	ini.set_string ("sec", "item", "val"sv, false);

	const std::string out = ini.save_to_buffer ();
	EXPECT_NE (out.find ("item=val"), std::string::npos);
	EXPECT_EQ (out.find ("item[]=val"), std::string::npos);
}

TEST (INI, array_bracket_roundtrip)
{
	const std::string buf =
		"[sys102]\n"
		"hwid[]=DD110002\n"
		"dxir[]=F1110016\n"
		"dxir[]=F1110017\n"
		"refdxmd[]=F0110014\n"
		"dxmd[]=F011005E\n"
		"\n"
		"[sys106]\n"
		"hwid[]=DD110006\n"
		"dxmd[]=F011006C\n";

	INI ini;
	ini.load_buffer (buf, false, false);

	const std::string out1 = ini.save_to_buffer ();

	/* Single-entry arrays must use [] */
	EXPECT_NE (out1.find ("hwid[]=DD110002"), std::string::npos);
	EXPECT_NE (out1.find ("hwid[]=DD110006"), std::string::npos);
	EXPECT_NE (out1.find ("dxmd[]=F011005E"), std::string::npos);
	EXPECT_NE (out1.find ("dxmd[]=F011006C"), std::string::npos);
	EXPECT_NE (out1.find ("refdxmd[]=F0110014"), std::string::npos);

	/* Multi-entry arrays must use [] */
	EXPECT_NE (out1.find ("dxir[]=F1110016"), std::string::npos);
	EXPECT_NE (out1.find ("dxir[]=F1110017"), std::string::npos);

	/* Reload and re-save — brackets must survive */
	INI ini2;
	ini2.load_buffer (out1, false, false);
	const std::string out2 = ini2.save_to_buffer ();
	EXPECT_EQ (out1, out2);
}

TEST (INI, mixed_plain_and_array_keys)
{
	const std::string buf =
		"[main]\n"
		"name=alpha\n"
		"count=42\n"
		"list[]=a\n"
		"list[]=b\n"
		"single[]=only\n";

	INI ini;
	ini.load_buffer (buf, false, false);

	const std::string out = ini.save_to_buffer ();

	/* Plain keys stay plain */
	EXPECT_NE (out.find ("name=alpha"), std::string::npos);
	EXPECT_EQ (out.find ("name[]="), std::string::npos);
	EXPECT_NE (out.find ("count=42"), std::string::npos);
	EXPECT_EQ (out.find ("count[]="), std::string::npos);

	/* Array keys stay array */
	EXPECT_NE (out.find ("list[]=a"), std::string::npos);
	EXPECT_NE (out.find ("list[]=b"), std::string::npos);
	EXPECT_NE (out.find ("single[]=only"), std::string::npos);
	EXPECT_EQ (out.find ("single=only"), std::string::npos);
}

TEST (INI, save_to_file_preserves_array_brackets)
{
	const std::string buf =
		"[sys101]\n"
		"hwid[]=DD110001\n"
		"dxmd[]=F011005E\n";

	INI ini;
	ini.load_buffer (buf, false, false);

	TempIniFile tmp (make_temp_ini_path ());
	EXPECT_NO_THROW (ini.save_to_file (tmp.path ()));

	INI restored;
	EXPECT_NO_THROW (restored.load_file (tmp.path ()));

	const std::string out = restored.save_to_buffer ();
	EXPECT_NE (out.find ("hwid[]=DD110001"), std::string::npos);
	EXPECT_NE (out.find ("dxmd[]=F011005E"), std::string::npos);
}

TEST (INI, AtomicSaveSupportsNameMaxBasenameAndRejectsEmbeddedNul)
{
	INI ini {};
	ini.set_string ("main", "value", "long-name"sv);
	const std::string basename {std::string (255, 'n')};
	TempIniFile target {"./test/"s + basename};
	EXPECT_NO_THROW (ini.save_to_file (target.path ()));
	INI restored {target.path ()};
	EXPECT_EQ ("long-name"sv, restored.get_string ("main", "value"));

	TempIniFile nul_prefix {make_temp_ini_path ()};
	std::string nul_name {nul_prefix.path ()};
	nul_name.push_back ('\0');
	nul_name.append ("ignored");
	EXPECT_THROW (ini.save_to_file (std::string_view {nul_name.data (), nul_name.size ()}), CommonException);
	EXPECT_FALSE (FS::is_file (nul_prefix.path ()));
}

TEST (INI, ShFileOverloadRejectsAlreadyOpenedFileAndHonorsPublication)
{
	INI ini;
	ini.set_string ("main", "value", "new"sv);
	TempIniFile stage (make_temp_ini_path ());
	TempIniFile final (make_temp_ini_path ());

	ShFile opened (stage.path (), ShFile::mRW);
	EXPECT_THROW (ini.save_to_file (opened), CommonException);
	EXPECT_TRUE (opened.is_opened ());
	opened.close ();
	::unlink (stage.path ().c_str ());

	int close_callbacks {0};
	int rename_callbacks {0};
	ShFile publishing;
	publishing.set_file_name (stage.path (), ShFile::mBRANDNEW);
	publishing.set_mask (ShFile::mask600);
	publishing.set_rename_on_close_file_name (final.path ());
	publishing.set_callback ([&close_callbacks, &rename_callbacks](ShFile &, const ShFile::CallbackAction action) -> bool {
		if (ShFile::CallbackAction::CLOSE == action) {
			++close_callbacks;
		}
		if (ShFile::CallbackAction::RENAME == action) {
			++rename_callbacks;
		}
		return true;
	});
	EXPECT_NO_THROW (ini.save_to_file (publishing));
	EXPECT_EQ (1, close_callbacks);
	EXPECT_EQ (1, rename_callbacks);
	INI restored (final.path ());
	EXPECT_EQ ("new"sv, restored.get_string ("main", "value"));
}

#ifndef OS_WIN
TEST (INI, AtomicSavePreservesRegularModeOwnerAndOriginalOnFailure)
{
	INI ini;
	ini.set_string ("main", "value", "replacement"sv);
	TempIniFile target (make_temp_ini_path ());
	{
		ShFile original (target.path (), ShFile::mW, 0640);
		original.write ("[main]\nvalue=original\n"sv);
	}
	struct stat before {};
	ASSERT_EQ (0, ::stat (target.path ().c_str (), &before));
	EXPECT_NO_THROW (ini.save_to_file (target.path ()));
	struct stat after {};
	ASSERT_EQ (0, ::stat (target.path ().c_str (), &after));
	EXPECT_EQ (before.st_uid, after.st_uid);
	EXPECT_EQ (before.st_gid, after.st_gid);
	EXPECT_EQ (before.st_mode & 07777, after.st_mode & 07777);
	INI restored (target.path ());
	EXPECT_EQ ("replacement"sv, restored.get_string ("main", "value"));

	const std::string directory {target.path () + ".dir"s};
	ASSERT_EQ (0, ::mkdir (directory.c_str (), 0700));
	const std::string protected_target {directory + "/config.ini"s};
	{
		ShFile original (protected_target, ShFile::mW, 0600);
		original.write ("[main]\nvalue=keep\n"sv);
	}
	ASSERT_EQ (0, ::chmod (directory.c_str (), 0500));
	if (0 != ::geteuid ()) {
		EXPECT_THROW (ini.save_to_file (protected_target), CommonException);
	}
	ASSERT_EQ (0, ::chmod (directory.c_str (), 0700));
	INI kept (protected_target);
	EXPECT_EQ ("keep"sv, kept.get_string ("main", "value"));
	EXPECT_EQ (0, ::unlink (protected_target.c_str ()));
	EXPECT_EQ (0, ::rmdir (directory.c_str ()));
}

#ifdef OS_LINUX
TEST (INI, AtomicSavePreservesExplicitAccessAcl)
{
	INI ini {};
	ini.set_string ("main", "value", "replacement"sv);
	TempIniFile target {make_temp_ini_path ()};
	{
		ShFile original {target.path (), ShFile::mW, 0640};
		original.write ("[main]\nvalue=original\n"sv);
	}
	const std::string acl {make_posix_acl_xattr ({
		{ACL_USER_OBJ, ACL_READ | ACL_WRITE, static_cast<uint32_t> (ACL_UNDEFINED_ID)},
		{ACL_USER, ACL_READ, static_cast<uint32_t> (::getuid ())},
		{ACL_GROUP_OBJ, ACL_READ, static_cast<uint32_t> (ACL_UNDEFINED_ID)},
		{ACL_MASK, ACL_READ, static_cast<uint32_t> (ACL_UNDEFINED_ID)},
		{ACL_OTHER, 0, static_cast<uint32_t> (ACL_UNDEFINED_ID)},
	})};
	if (0 != ::setxattr (target.path ().c_str (), "system.posix_acl_access", acl.data (), acl.size (), 0)) {
		EXPECT_TRUE (acl_unavailable_errno (errno));
		return;
	}
	const std::optional<std::string> before_acl {read_access_acl_xattr (target.path ())};
	ASSERT_TRUE (before_acl.has_value ());
	struct stat before {};
	ASSERT_EQ (0, ::stat (target.path ().c_str (), &before));

	EXPECT_NO_THROW (ini.save_to_file (target.path ()));
	const std::optional<std::string> after_acl {read_access_acl_xattr (target.path ())};
	ASSERT_TRUE (after_acl.has_value ());
	EXPECT_EQ (before_acl.value (), after_acl.value ());
	struct stat after {};
	ASSERT_EQ (0, ::stat (target.path ().c_str (), &after));
	EXPECT_EQ (before.st_mode & 07777, after.st_mode & 07777);
	EXPECT_EQ (before.st_uid, after.st_uid);
	EXPECT_EQ (before.st_gid, after.st_gid);
}

TEST (INI, AtomicSaveDoesNotInheritAccessAclMissingFromTarget)
{
	INI ini {};
	ini.set_string ("main", "value", "replacement"sv);
	TempIniDirectory directory {make_temp_ini_path () + ".acl-dir"s};
	ASSERT_EQ (0, ::mkdir (directory.path ().c_str (), 0700));
	const std::string target {directory.path () + "/config.ini"s};
	{
		ShFile original {target, ShFile::mW, 0640};
		original.write ("[main]\nvalue=original\n"sv);
	}
	errno = 0;
	ASSERT_EQ (-1, ::getxattr (target.c_str (), "system.posix_acl_access", nullptr, 0));
	ASSERT_EQ (ENODATA, errno);

	const std::string default_acl {make_posix_acl_xattr ({
		{ACL_USER_OBJ, ACL_READ | ACL_WRITE | ACL_EXECUTE, static_cast<uint32_t> (ACL_UNDEFINED_ID)},
		{ACL_USER, ACL_READ | ACL_EXECUTE, static_cast<uint32_t> (::getuid ())},
		{ACL_GROUP_OBJ, ACL_READ | ACL_EXECUTE, static_cast<uint32_t> (ACL_UNDEFINED_ID)},
		{ACL_MASK, ACL_READ | ACL_EXECUTE, static_cast<uint32_t> (ACL_UNDEFINED_ID)},
		{ACL_OTHER, 0, static_cast<uint32_t> (ACL_UNDEFINED_ID)},
	})};
	if (0 != ::setxattr (directory.path ().c_str (), "system.posix_acl_default", default_acl.data (), default_acl.size (), 0)) {
		EXPECT_TRUE (acl_unavailable_errno (errno));
		return;
	}

	EXPECT_NO_THROW (ini.save_to_file (target));
	errno = 0;
	EXPECT_EQ (-1, ::getxattr (target.c_str (), "system.posix_acl_access", nullptr, 0));
	EXPECT_EQ (ENODATA, errno);
	struct stat after {};
	ASSERT_EQ (0, ::stat (target.c_str (), &after));
	EXPECT_EQ (static_cast<mode_t> (0640), after.st_mode & 07777);
}

TEST (INI, AtomicSavePermissionFailureIsValidWithElevatedPrivileges)
{
	INI ini {};
	ini.set_string ("main", "value", "must-not-publish"sv);
	struct stat before {};
	ASSERT_EQ (0, ::stat ("/proc/self/status", &before));
	ASSERT_TRUE (S_ISREG (before.st_mode));
	EXPECT_THROW (ini.save_to_file ("/proc/self/status"sv), CommonException);
	struct stat after {};
	ASSERT_EQ (0, ::stat ("/proc/self/status", &after));
	EXPECT_EQ (before.st_dev, after.st_dev);
	EXPECT_EQ (before.st_ino, after.st_ino);
}
#endif // OS_LINUX

TEST (INI, AtomicSavePreservesExistingAndDanglingSymlinks)
{
	INI ini;
	ini.set_string ("main", "value", "through-link"sv);
	TempIniFile target (make_temp_ini_path ());
	TempIniFile link (make_temp_ini_path ());
	{
		ShFile original (target.path (), ShFile::mW, 0640);
		original.write ("[main]\nvalue=old\n"sv);
	}
	const std::string absolute_target {std::filesystem::absolute (target.path ()).string ()};
	ASSERT_EQ (0, ::symlink (absolute_target.c_str (), link.path ().c_str ()));
	EXPECT_NO_THROW (ini.save_to_file (link.path ()));
	struct stat lst {};
	ASSERT_EQ (0, ::lstat (link.path ().c_str (), &lst));
	EXPECT_TRUE (S_ISLNK (lst.st_mode));
	INI restored (target.path ());
	EXPECT_EQ ("through-link"sv, restored.get_string ("main", "value"));
	EXPECT_EQ (0, ::unlink (link.path ().c_str ()));

	TempIniFile dangling_target (make_temp_ini_path ());
	TempIniFile dangling_link (make_temp_ini_path ());
	const std::string absolute_dangling {std::filesystem::absolute (dangling_target.path ()).string ()};
	ASSERT_EQ (0, ::symlink (absolute_dangling.c_str (), dangling_link.path ().c_str ()));
	EXPECT_NO_THROW (ini.save_to_file (dangling_link.path ()));
	ASSERT_EQ (0, ::lstat (dangling_link.path ().c_str (), &lst));
	EXPECT_TRUE (S_ISLNK (lst.st_mode));
	INI dangling_restored (dangling_target.path ());
	EXPECT_EQ ("through-link"sv, dangling_restored.get_string ("main", "value"));
	EXPECT_EQ (0, ::unlink (dangling_link.path ().c_str ()));
}

TEST (INI, NonRegularDestinationIsNotReplaced)
{
	INI ini;
	ini.set_string ("main", "value", "discarded"sv);
	struct stat before {};
	ASSERT_EQ (0, ::stat ("/dev/null", &before));
	ASSERT_TRUE (S_ISCHR (before.st_mode));
	EXPECT_NO_THROW (ini.save_to_file ("/dev/null"sv));
	struct stat after {};
	ASSERT_EQ (0, ::stat ("/dev/null", &after));
	EXPECT_TRUE (S_ISCHR (after.st_mode));
	EXPECT_EQ (before.st_rdev, after.st_rdev);
}

#ifdef SHAGA_THREADING
TEST (INI, ConcurrentAtomicSavesRemainParseable)
{
	TempIniFile target (make_temp_ini_path ());
	std::vector<std::thread> workers;
	std::atomic<size_t> successful {0};
	for (size_t worker {0}; (worker < 6); ++worker) {
		workers.emplace_back ([worker, &target, &successful]() {
			INI ini;
			ini.set_int ("main", "worker", worker);
			for (size_t iteration {0}; (iteration < 20); ++iteration) {
				try {
					ini.save_to_file (target.path ());
					++successful;
				}
				catch (const CommonException &) { }
			}
		});
	}
	for (std::thread &worker : workers) {
		worker.join ();
	}

	INI restored (target.path ());
	EXPECT_GT (successful, 0u);
	EXPECT_LE (restored.get_uint64 ("main", "worker", UINT64_MAX), 5u);
}
#endif // SHAGA_THREADING
#endif // OS_WIN

TEST (INI, invalid_references_leave_values_and_array_shape_untouched)
{
	INI ini;
	ini.load_buffer ("[s]\nkeep=ok\nkeep&=missing\nkeep[]&=missing\nghost&=missing\nphantom[]&=s//keep\nkeep&=\n"sv, false, false, true);
	INI expected;
	expected.load_buffer ("[s]\nkeep=ok\n"sv, false, false);
	EXPECT_EQ (expected.save_to_buffer (), ini.save_to_buffer ());
	EXPECT_EQ (expected.save_to_json (), ini.save_to_json ());

	for (const auto line : {"=x"sv, "[]=x"sv, "&=x"sv, "[]&=x"sv, "x&="sv, "x[]&=  "sv, "x&=/a"sv, "x&=s/"sv, "x&=s//a"sv, "x&=s/a/b"sv}) {
		EXPECT_THROW (ini.load_buffer ("[s]\na=ok\n"s + std::string (line), false, false, false), CommonException);
	}
}

TEST (INI, references_copy_before_replacement_and_append)
{
	INI ini;
	ini.load_buffer ("[s]\na=one\na&=a\nb&=a\nb[]&=b\n[t]\nc&=s/b\nc[]&=s/a\n"sv, false, false);
	EXPECT_EQ ((COMMON_LIST {"one", "one", "one"}), ini.get_list ("t", "c"));
}

TEST (INI, empty_values_roundtrip_in_both_modes)
{
	for (const bool lenient : {false, true}) {
		INI ini;
		ini.load_buffer ("[s]\nx=\ny[]=\nz[]=one\nz[]=   \ncopy&=x\n"sv, false, false, lenient);
		EXPECT_EQ (""s, ini.get_string ("s", "x", "missing"sv));
		EXPECT_EQ (""s, ini.get_string ("s", "copy", "missing"sv));
		EXPECT_EQ ((COMMON_LIST {""}), ini.get_list ("s", "y"));
		EXPECT_EQ ((COMMON_LIST {"one", ""}), ini.get_list ("s", "z"));
		const std::string saved {ini.save_to_buffer ()};
		EXPECT_NE (std::string::npos, saved.find ("y[]="));
		INI restored;
		restored.load_buffer (saved, false, false, lenient);
		EXPECT_EQ (saved, restored.save_to_buffer ());
		TempIniFile file {make_temp_ini_path ()};
		ini.save_to_file (file.path ());
		restored.load_file (file.path (), false, false, lenient);
		EXPECT_EQ (saved, restored.save_to_buffer ());
	}
}
