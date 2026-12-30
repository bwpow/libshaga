/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include "shaga/common.h"

#ifdef OS_LINUX

#include <sys/epoll.h>
#include <pwd.h>
#include <grp.h>
#include <fcntl.h>
#include <sys/stat.h>

namespace shaga {

	UNIQUE_SOCKET LINUX::get_namespace_fd_by_pid (const int pid, const int type)
	{
		std::string fname ("/proc/"sv);
		if (0 == pid) {
			fname.append ("self"sv);
		}
		else {
			fname.append (STR::from_int (pid));
		}
		fname.append ("/ns/"sv);

		switch (type) {
			#ifdef CLONE_NEWCGROUP
			case CLONE_NEWCGROUP:
				fname.append ("cgroup"sv);
				break;
			#endif // CLONE_NEWCGROUP

			#ifdef CLONE_NEWIPC
			case CLONE_NEWIPC:
				fname.append ("ipc"sv);
				break;
			#endif // CLONE_NEWIPC

			#ifdef CLONE_NEWNET
			case CLONE_NEWNET:
				fname.append ("net"sv);
				break;
			#endif // CLONE_NEWNET

			#ifdef CLONE_NEWNS
			case CLONE_NEWNS:
				fname.append ("mnt"sv);
				break;
			#endif // CLONE_NEWNS

			#ifdef CLONE_NEWPID
			case CLONE_NEWPID:
				fname.append ("pid"sv);
				break;
			#endif // CLONE_NEWPID

			#ifdef CLONE_NEWUSER
			case CLONE_NEWUSER:
				fname.append ("user"sv);
				break;
			#endif // CLONE_NEWUSER

			#ifdef CLONE_NEWUTS
			case CLONE_NEWUTS:
				fname.append ("uts"sv);
				break;
			#endif // CLONE_NEWUTS

			default:
				cThrow ("Unknown or unsupported type '{}'"sv, type);
		}

		const int fd = ::open (fname.c_str (), O_RDONLY);
		if (fd < 0) {
			cThrow ("Error opening file '{}': {}"sv, fname, strerror (errno));
		}

		return std::make_unique<ShSocket> (fd);
	}

	UNIQUE_SOCKET LINUX::get_namespace_fd_by_name (const std::string_view name, const int type)
	{
		if (true == STR::has_iprefix (name, "pid:")) {
			const int pid = STR::to_int<int> (name.substr (4));
			return get_namespace_fd_by_pid (pid, type);
		}
		else if (true == STR::icompare (name, "self")) {
			return get_namespace_fd_by_pid (0, type);
		}

		std::string fname ("/run/"sv);

		switch (type) {
			#ifdef CLONE_NEWNET
			case CLONE_NEWNET:
				fname.append ("netns"sv);
				break;
			#endif // CLONE_NEWNET

			default:
				cThrow ("Unknown or unsupported type '{}'"sv, type);
		}

		fname.append ("/"sv);
		fname.append (name);

		const int fd = ::open (fname.c_str (), O_RDONLY);
		if (fd < 0) {
			cThrow ("Error opening file '{}': {}"sv, fname, strerror (errno));
		}

		return std::make_unique<ShSocket> (fd);
	}

	UNIQUE_SOCKET LINUX::get_self_namespace_fd (const int type)
	{
		return get_namespace_fd_by_pid (0, type);
	}

	void LINUX::set_namespace (const int fd, const int type)
	{
		const int ret = ::setns (fd, type);
		if (ret != 0) {
			cThrow ("Error setting namespace: {}"sv, strerror (errno));
		}
	}

	void LINUX::set_namespace (const std::string_view name, const int type)
	{
		auto fd = get_namespace_fd_by_name (name, type);
		set_namespace (fd->get (), type);
	}

	void LINUX::add_to_epoll (int sock, const uint32_t ev, int epoll_fd, const bool should_modify_if_exists)
	{
		if (sock < 0) {
			return;
		}

		struct epoll_event e;
		::memset (&e, 0, sizeof (e));
		e.events = ev;
		e.data.fd = sock;

		if (::epoll_ctl (epoll_fd, EPOLL_CTL_ADD, sock, &e) == -1) {
			if (EEXIST == errno && true == should_modify_if_exists) {
				if (epoll_ctl (epoll_fd, EPOLL_CTL_MOD, sock, &e) == -1) {
					cThrow ("Unable to modify file descriptor in epoll: {}"sv, strerror (errno));
				}
			}
			else {
				cThrow ("Unable to add new file descriptor to epoll: {}"sv, strerror (errno));
			}
		}
	}

	void LINUX::modify_epoll (int sock, const uint32_t ev, int epoll_fd)
	{
		if (sock < 0) {
			return;
		}

		struct epoll_event e;
		::memset (&e, 0, sizeof (e));
		e.events = ev;
		e.data.fd = sock;

		if (::epoll_ctl (epoll_fd, EPOLL_CTL_MOD, sock, &e) == -1) {
			cThrow ("Unable to modify file descriptor in epoll: {}"sv, strerror (errno));
		}
	}

	void LINUX::remove_from_epoll (int sock, int epoll_fd, const bool ignore_failure)
	{
		if (sock < 0) {
			return;
		}

		if (::epoll_ctl (epoll_fd, EPOLL_CTL_DEL, sock, nullptr) == -1) {
			if (false == ignore_failure) {
				cThrow ("Unable to remove file descriptor from epoll: {}"sv, strerror (errno));
			}
		}
	}

	HEDLEY_WARN_UNUSED_RESULT bool LINUX::login_to_uid (const std::string_view text, uid_t &uid)
	{
		bool ok = false;

		long bufsize = ::sysconf (_SC_GETPW_R_SIZE_MAX);
		if (bufsize == -1) {
			bufsize = 16384;
		}

		char *buf = reinterpret_cast<char *> (::malloc (bufsize));
		if (nullptr == buf) {
			cThrow ("Alloc failed"sv);
		}

		try {
			struct passwd pwd;
			struct passwd *result;

			int ret = getpwnam_r (s_c_str (text), &pwd, buf, bufsize, &result);
			if (ret == 0) {
				if (result != nullptr) {
					uid = static_cast<int> (pwd.pw_uid);
					ok = true;
				}
			}
			else {
				cThrow ("getpwnam_r error: {}"sv, strerror (ret));
			}
		}
		catch (...) {
			::free (buf);
			throw;
		}
		::free (buf);

		return ok;
	}

	HEDLEY_WARN_UNUSED_RESULT bool LINUX::group_to_gid (const std::string_view text, gid_t &gid)
	{
		bool ok = false;

		long bufsize = ::sysconf (_SC_GETGR_R_SIZE_MAX);
		if (bufsize == -1) {
			bufsize = 16'384;
		}

		char *buf = reinterpret_cast<char *> (::malloc (bufsize));
		if (nullptr == buf) {
			cThrow ("Alloc failed"sv);
		}

		try {
			struct group grp;
			struct group *result;

			int ret = getgrnam_r (s_c_str (text), &grp, buf, bufsize, &result);
			if (ret == 0) {
				if (result != nullptr) {
					gid = static_cast<int> (grp.gr_gid);
					ok = true;
				}
			}
			else {
				cThrow ("getgrnam_r error: {}"sv, strerror (ret));
			}
		}
		catch (...) {
			::free (buf);
			throw;
		}
		::free (buf);

		return ok;
	}

	template <typename ID>
	static void resolve_socket_id (const std::string_view kind, const std::string_view name, const std::string_view fallback,
			bool (*lookup) (std::string_view, ID &), ID &id)
	{
		if (true == name.empty ()) {
			return;
		}
		for (const auto candidate : {name, fallback}) {
			if (true == candidate.empty ()) {
				break;
			}
			if (std::string_view::npos != candidate.find ('\0')) {
				cThrow ("Embedded NUL in socket {}"sv, kind);
			}
			if (true == lookup (candidate, id)) {
				if (static_cast<ID> (-1) == id) {
					cThrow ("Invalid socket {} '{}'"sv, kind, candidate);
				}
				return;
			}
		}
		if (false == fallback.empty ()) {
			cThrow ("Invalid socket {} '{}' and fallback '{}'"sv, kind, name, fallback);
		}
		cThrow ("Invalid socket {} '{}'"sv, kind, name);
	}

	LINUX::SocketPermissions::SocketPermissions (const std::string_view mode, const std::string_view user, const std::string_view group) :
		SocketPermissions {mode, user, group, {}, {}}
	{ }

	LINUX::SocketPermissions::SocketPermissions (const std::string_view mode, const std::string_view user, const std::string_view group,
			const std::string_view user_fallback, const std::string_view group_fallback)
	{
		if ((true == mode.empty ()) || (std::string_view::npos != mode.find_first_not_of ("01234567"sv))) {
			cThrow ("Invalid socket mode '{}': expected octal 0000..0777"sv, mode);
		}
		for (const char digit : mode) {
			_mode = (_mode * 8) + (digit - '0');
			if (_mode > 0777) {
				cThrow ("Socket mode '{}' exceeds 0777"sv, mode);
			}
		}

		resolve_socket_id ("user"sv, user, user_fallback, login_to_uid, _uid);
		resolve_socket_id ("group"sv, group, group_fallback, group_to_gid, _gid);
	}

	void LINUX::SocketPermissions::apply (const std::string &path, const dev_t device, const ino_t inode) const
	{
		if (std::string::npos != path.find ('\0')) {
			cThrow ("Embedded NUL in socket path"sv);
		}
		// Pin the filesystem node. The listening descriptor refers to a different inode.
		const int fd {::open (path.c_str (), O_PATH | O_NOFOLLOW | O_CLOEXEC)};
		if (fd < 0) {
			cThrow ("Unable to open socket node '{}': {}"sv, path, strerror (errno));
		}
		const ShSocket pin {fd};
		struct stat st {};
		if ((0 != ::fstat (fd, &st)) || (false == S_ISSOCK (st.st_mode)) ||
				(device != st.st_dev) || (inode != st.st_ino) || (::geteuid () != st.st_uid)) {
			cThrow ("Expected freshly bound socket at '{}'"sv, path);
		}

		// On older Linux chmod cannot use O_PATH directly. Keep the pin across
		// both changes, even if chown gives another user rename rights in /dev/shm.
		const std::string node {"/proc/self/fd/"s + std::to_string (fd)};
		const bool owner {(static_cast<uid_t> (-1) != _uid)};
		const bool group {(static_cast<gid_t> (-1) != _gid)};
		const uid_t uid {(true == owner) ? _uid : st.st_uid};
		const gid_t gid {(true == group) ? _gid : st.st_gid};
		if (((true == owner) || (true == group)) && (0 != ::chown (node.c_str (), _uid, _gid))) {
			cThrow ("Unable to chown socket '{}': {}"sv, path, strerror (errno));
		}
		if (0 != ::chmod (node.c_str (), _mode)) {
			cThrow ("Unable to chmod socket '{}': {}"sv, path, strerror (errno));
		}
		if ((0 != ::lstat (path.c_str (), &st)) || (false == S_ISSOCK (st.st_mode)) ||
				(device != st.st_dev) || (inode != st.st_ino) || (uid != st.st_uid) ||
				(gid != st.st_gid) || (_mode != (st.st_mode & 07777))) {
			cThrow ("Socket '{}' changed or permissions did not take effect"sv, path);
		}
	}

	HEDLEY_WARN_UNUSED_RESULT bool LINUX::is_file_used (const std::string_view fname)
	{
		struct stat dst;
		try {
			dst = FS::file_stat (fname);
		}
		catch (...) {
			/* Ignore, can't open file */
			return false;
		}

		bool found {false};

		FS::glob_interruptable ("/proc/*/fd/*", [&](const std::string_view file) -> bool {
			try {
				const auto st = FS::file_stat (file);
				if (dst.st_ino == st.st_ino && dst.st_dev == st.st_dev) {
					found = true;
					/* End loop */
					return false;
				}
			}
			catch (...) { /* Ignore, can't open file */ }

			/* Continue */
			return true;
		});

		return found;
	}
}
#endif // OS_LINUX
