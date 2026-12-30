/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#ifdef OS_LINUX
#include <gtest/gtest.h>
#include <fcntl.h>
#include <grp.h>
#include <pwd.h>
#include <sys/stat.h>
#include <sys/un.h>

using namespace shaga;

TEST (SocketPermissions, Validation)
{
	for (const auto mode : {"", "-1", "+1", "08", "1000", "0660 ", "0x40", "777777777777"}) {
		EXPECT_THROW ((LINUX::SocketPermissions {mode}), std::exception);
	}
	EXPECT_THROW ((LINUX::SocketPermissions {"660", "missing/socket-user"}), std::exception);
	EXPECT_THROW ((LINUX::SocketPermissions {"660", "", "missing/socket-group"}), std::exception);
	EXPECT_THROW ((LINUX::SocketPermissions {"660", "user\0hidden"sv}), std::exception);
}

TEST (SocketPermissions, Fallback)
{
	constexpr auto missing {"missing/socket-id"sv};
	constexpr auto malformed {"root\0hidden"sv};
	EXPECT_NO_THROW ((LINUX::SocketPermissions {"0660", missing, missing, "root", "root"}));
	EXPECT_NO_THROW ((LINUX::SocketPermissions {"0660", "root", "root", malformed, malformed}));
	EXPECT_THROW ((LINUX::SocketPermissions {"0780", missing, missing, "root", "root"}), std::exception);
	EXPECT_THROW ((LINUX::SocketPermissions {"660", malformed, "", "root", ""}), std::exception);
	EXPECT_THROW ((LINUX::SocketPermissions {"660", "", malformed, "", "root"}), std::exception);
	for (const auto fallback : {""sv, "missing/fallback"sv, malformed}) {
		EXPECT_THROW ((LINUX::SocketPermissions {"660", missing, "", fallback, "root"}), std::exception);
		EXPECT_THROW ((LINUX::SocketPermissions {"660", "", missing, "root", fallback}), std::exception);
	}
}

TEST (SocketPermissions, BoundNode)
{
	const auto base {::getenv ("TMPDIR")};
	std::string dir {std::string {(nullptr == base) ? "." : base} + "/permissions.XXXXXX"};
	ASSERT_NE (nullptr, ::mkdtemp (dir.data ()));
	const std::string path {dir + "/s"};
	const std::string link {dir + "/l"};
	sockaddr_un addr {};
	ASSERT_LT (path.size (), sizeof (addr.sun_path));
	addr.sun_family = AF_UNIX;
	std::memcpy (addr.sun_path, path.c_str (), path.size () + 1);
	const ShSocket listener {AF_UNIX, SOCK_STREAM, 0};
	ASSERT_EQ (0, ::bind (listener.get (), reinterpret_cast<sockaddr *> (&addr), sizeof (addr)));
	struct stat st {};
	ASSERT_EQ (0, ::lstat (path.c_str (), &st));
	const auto user {::getpwuid (::geteuid ())};
	ASSERT_NE (nullptr, user);
	const std::string name {user->pw_name};
	const auto group {::getgrgid (st.st_gid)};
	ASSERT_NE (nullptr, group);
	const std::string group_name {group->gr_name};
	const auto check {[&] (const LINUX::SocketPermissions &permissions, const mode_t mode) {
		permissions.apply (path, st.st_dev, st.st_ino);
		struct stat current {};
		ASSERT_EQ (0, ::lstat (path.c_str (), &current));
		EXPECT_EQ (st.st_uid, current.st_uid);
		EXPECT_EQ (st.st_gid, current.st_gid);
		EXPECT_EQ (mode, current.st_mode & 07777);
	}};
	check (LINUX::SocketPermissions {"0000"}, 0);
	check (LINUX::SocketPermissions {"777", name}, 0777);
	check (LINUX::SocketPermissions {"0600", "", group_name}, 0600);
	check (LINUX::SocketPermissions {"0660", name, group_name}, 0660);
	check (LINUX::SocketPermissions {"0600", "", "", "missing/user", "missing/group"}, 0600);
	check (LINUX::SocketPermissions {"0640", "missing/user", group_name, name, "missing/group"}, 0640);
	check (LINUX::SocketPermissions {"0660", name, "missing/group", "missing/user", group_name}, 0660);
	const LINUX::SocketPermissions change {"0666"};
	EXPECT_THROW (change.apply (path, st.st_dev, st.st_ino + 1), std::exception);
	ASSERT_EQ (0, ::symlink ("s", link.c_str ()));
	EXPECT_THROW (change.apply (link, st.st_dev, st.st_ino), std::exception);
	ASSERT_EQ (0, ::lstat (path.c_str (), &st));
	EXPECT_EQ (0660u, st.st_mode & 0777);
	ASSERT_EQ (0, ::unlink (link.c_str ()));
	ASSERT_EQ (0, ::unlink (path.c_str ()));
	const int file {::open (path.c_str (), O_CREAT | O_EXCL | O_WRONLY, 0600)};
	ASSERT_LE (0, file);
	ASSERT_EQ (0, ::fstat (file, &st));
	EXPECT_THROW (change.apply (path, st.st_dev, st.st_ino), std::exception);
	struct stat after {};
	ASSERT_EQ (0, ::fstat (file, &after));
	EXPECT_EQ (st.st_mode, after.st_mode);
	ASSERT_EQ (0, ::close (file));
	ASSERT_EQ (0, ::unlink (path.c_str ()));
	ASSERT_EQ (0, ::rmdir (dir.c_str ()));
}
#endif
