/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include "shaga/common.h"

#include <fcntl.h>

#ifdef OS_WIN
	#include <io.h>
	#include <sys/utime.h>
#else
	#include <sys/file.h>
	#include <utime.h>
#endif // OS_WIN

namespace shaga {
	struct _FileIdentity {
		uint64_t device {0};
		uint64_t inode {0};
		bool valid {false};
	};

	static _FileIdentity _get_fd_identity (const int fd) noexcept
	{
		_FileIdentity identity {};
		#ifdef OS_WIN
			const intptr_t native_handle {::_get_osfhandle (fd)};
			if (-1 == native_handle) {
				return identity;
			}
			BY_HANDLE_FILE_INFORMATION information {};
			if (FALSE == ::GetFileInformationByHandle (reinterpret_cast<HANDLE> (native_handle), &information)) {
				return identity;
			}
			identity.device = static_cast<uint64_t> (information.dwVolumeSerialNumber);
			identity.inode = (static_cast<uint64_t> (information.nFileIndexHigh) << 32) | static_cast<uint64_t> (information.nFileIndexLow);
			if (0 == identity.inode) {
				return identity;
			}
		#else
			struct stat st {};
			if (0 != ::fstat (fd, &st)) {
				return identity;
			}
			identity.device = static_cast<uint64_t> (st.st_dev);
			identity.inode = static_cast<uint64_t> (st.st_ino);
		#endif // OS_WIN
		identity.valid = true;
		return identity;
	}

	static bool _path_matches_identity (const std::string &filename, const _FileIdentity &identity) noexcept
	{
		if (false == identity.valid) {
			return false;
		}

		#ifdef OS_WIN
			const HANDLE handle {::CreateFileA (filename.c_str (), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT | FILE_FLAG_BACKUP_SEMANTICS, nullptr)};
			if (INVALID_HANDLE_VALUE == handle) {
				return false;
			}
			BY_HANDLE_FILE_INFORMATION information {};
			const BOOL information_valid {::GetFileInformationByHandle (handle, &information)};
			(void) ::CloseHandle (handle);
			if (FALSE == information_valid) {
				return false;
			}
			const uint64_t device {static_cast<uint64_t> (information.dwVolumeSerialNumber)};
			const uint64_t inode {(static_cast<uint64_t> (information.nFileIndexHigh) << 32) | static_cast<uint64_t> (information.nFileIndexLow)};
			return ((device == identity.device) && (inode == identity.inode));
		#else
			struct stat st {};
			if ((0 != ::lstat (filename.c_str (), &st)) || (true == S_ISLNK (st.st_mode))) {
				return false;
			}
			return ((static_cast<uint64_t> (st.st_dev) == identity.device) && (static_cast<uint64_t> (st.st_ino) == identity.inode));
		#endif // OS_WIN
	}

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Static functions  ///////////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	#ifndef OS_WIN
	static bool _resolve_dangling_symlink (const std::string &filename, std::string &resolved)
	{
		std::string current {filename};
		for (size_t count {0}; (count < 40); ++count) {
			struct stat st {};
			if (0 != ::lstat (current.c_str (), &st)) {
				if (ENOENT == errno) {
					resolved = current;
					return (current != filename);
				}
				return false;
			}

			if (false == S_ISLNK (st.st_mode)) {
				return false;
			}

			std::array<char, PATH_MAX + 1> link {};
			const ssize_t length {::readlink (current.c_str (), link.data (), PATH_MAX)};
			if (0 > length) {
				return false;
			}
			link.at (static_cast<size_t> (length)) = '\0';

			if ('/' == link.front ()) {
				current.assign (link.data (), static_cast<size_t> (length));
			}
			else {
				const size_t slash {current.find_last_of ('/')};
				if (std::string::npos == slash) {
					current.assign (link.data (), static_cast<size_t> (length));
				}
				else {
					current.erase (slash + 1);
					current.append (link.data (), static_cast<size_t> (length));
				}
			}
		}

		errno = ELOOP;
		return false;
	}
	#endif // OS_WIN

	static int _open_with_creation_tracking (const std::string &filename, const int flags, const mode_t mask, bool &created, std::string &creation_path)
	{
		created = false;
		creation_path = filename;

		if ((0 == (flags & O_CREAT)) || (0 != (flags & O_EXCL))) {
			const int fd {::open (filename.c_str (), flags, mask)};
			created = ((0 <= fd) && (0 != (flags & O_CREAT)) && (0 != (flags & O_EXCL)));
			return fd;
		}

		std::string open_path {filename};
		for (size_t attempt {0}; (attempt < 16); ++attempt) {
			int fd {::open (open_path.c_str (), flags | O_EXCL, mask)};
			if (0 <= fd) {
				created = true;
				creation_path = open_path;
				return fd;
			}
			if (EEXIST != errno) {
				return -1;
			}

			fd = ::open (open_path.c_str (), flags & ~O_CREAT, mask);
			if (0 <= fd) {
				return fd;
			}
			if (ENOENT != errno) {
				return -1;
			}

			#ifndef OS_WIN
				if (open_path == filename) {
					std::string resolved;
					if (true == _resolve_dangling_symlink (filename, resolved)) {
						open_path = std::move (resolved);
						creation_path = open_path;
					}
				}
			#endif // OS_WIN
		}

		errno = EAGAIN;
		return -1;
	}

	static void _unlink_matching_path_noexcept (const std::string &filename, const _FileIdentity &identity) noexcept
	{
		if (false == _path_matches_identity (filename, identity)) {
			return;
		}
		(void) ::unlink (filename.c_str ());
	}

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Private class methods  //////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Public class methods  ///////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	ShFile::ShFile ()
	{ }

	ShFile::ShFile (const std::string_view filename, const uint8_t mode, const mode_t mask, const bool do_open)
	{
		_filename.assign (filename);
		_mode = mode;
		_mask = mask;

		try {
			if (true == do_open) {
				open ();
			}
		}
		catch (...) {
			try {
				close (true);
			}
			catch (...) { }
			throw;
		}
	}

	ShFile::~ShFile ()
	{
		const bool unlink_after_close {(true == _unlink_on_destruct) && (true == _opened_path_identity_valid)};
		try {
			const bool suppress_publication {(0 < std::uncaught_exceptions ()) || (true == unlink_after_close)};
			close (suppress_publication);
		}
		catch (...) { /* Destructors must not throw. */ }

		if (true == unlink_after_close) {
			unlink_opened_path_noexcept ();
		}
	}

	void ShFile::mark_publication_failed (void) noexcept
	{
		_publication_failed = true;
	}

	void ShFile::set_publication_mask (const mode_t mask) noexcept
	{
		_mask = mask;
	}

	void ShFile::unlink_opened_path_noexcept (void) noexcept
	{
		if ((false == _opened_path_identity_valid) || (true == _filename.empty ())) {
			return;
		}

		const _FileIdentity identity {_opened_path_device, _opened_path_inode, true};
		if (false == _path_matches_identity (_filename, identity)) {
			return;
		}

		if (nullptr != _callback) {
			try { (void) _callback (*this, CallbackAction::UNLINK); } catch (...) { }
		}
		(void) ::unlink (_filename.c_str ());
	}

	void ShFile::set_unlink_on_destruct (const bool enable)
	{
		if ((true == enable) && (false == _opened_path_identity_valid) && (0 <= _fd)) {
			const _FileIdentity identity {_get_fd_identity (_fd)};
			if (true == identity.valid) {
				_opened_path_device = identity.device;
				_opened_path_inode = identity.inode;
				_opened_path_identity_valid = true;
			}
		}
		_unlink_on_destruct = enable;
	}

	void ShFile::set_callback (ShFileCallback callback)
	{
		_callback = callback;
	}

	void ShFile::unset_callback (void)
	{
		_callback = nullptr;
	}

	void ShFile::open (void)
	{
		if (_fd >= 0) {
			cThrow ("File is already opened"sv);
		}

		if (_filename.empty () == true) {
			cThrow ("Filename is not set"sv);
		}
		_opened_path_identity_valid = false;

#ifdef O_BINARY
		int flags {O_BINARY};
#else
		int flags {0};
#endif // O_BINARY

#ifdef O_NOCTTY
		flags |= O_NOCTTY;
#endif // O_NOCTTY

		if ((_mode & mREAD) && (_mode & mWRITE)) {
			flags |= O_RDWR | O_CREAT;
		}
		else if (_mode & mREAD) {
#if defined(O_NOATIME) && !defined(OS_WIN)
			flags |= O_RDONLY | O_NOATIME;
#else
			flags |= O_RDONLY;
#endif // defined(O_NOATIME) && !defined(OS_WIN)
		}
		else if (_mode & mWRITE) {
			flags |= O_WRONLY | O_CREAT;
		}
		else {
			cThrow ("Mode must contain at least mREAD or mWRITE flags"sv);
		}

		bool req_write = false;

		if (_mode & mAPPEND) {
			flags |= O_APPEND;
			req_write = true;
		}

#ifndef OS_WIN
		if (_mode & mSYNC) {
			flags |= O_SYNC;
		}
#endif // OS_WIN

		if (_mode & mTRUNC) {
			flags |= O_TRUNC;
			req_write = true;
		}

		if (_mode & mEXCL) {
			flags |= O_EXCL | O_CREAT;
			req_write = true;
		}

		if (_mode & mNOCREAT) {
			flags &= ~O_CREAT;
		}

		if (true == req_write && (_mode & mWRITE) == 0) {
			cThrow ("Flag mWRITE is required for this mode"sv);
		}

		if ((_mode & mNOCREAT) && (_mode & mEXCL)) {
			cThrow ("Flags mNOCREAT and mEXCL cannot be used together"sv);
		}

		const bool overwrite_callback_needed {(nullptr != _callback) && (0 != (_mode & mWRITE)) && (0 == (_mode & mEXCL)) && (0 == (_mode & mAPPEND))};
		bool overwrite_approved {false};
		if (true == overwrite_callback_needed) {
			struct stat existing_stat {};
			const bool regular_file_existed {(0 == ::stat (_filename.c_str (), &existing_stat)) && (true == S_ISREG (existing_stat.st_mode))};
			if ((true == regular_file_existed) && (false == _callback (*this, CallbackAction::OVERWRITE))) {
				cThrow ("Error opening file '{}': File already exists and overwriting is not allowed"sv, _filename);
			}
			overwrite_approved = regular_file_existed;
		}

		bool file_created {false};
		std::string creation_path;
		const bool delayed_truncate {(true == overwrite_callback_needed) && (0 != (flags & O_TRUNC))};
		const int open_flags {(true == delayed_truncate) ? (flags & ~O_TRUNC) : flags};
		int fd {_open_with_creation_tracking (_filename, open_flags, _mask, file_created, creation_path)};

#if defined(O_NOATIME) && !defined(OS_WIN)
		if ((0 > fd) && (EPERM == errno) && (0 != (_mode & mREAD)) && (0 == (_mode & mWRITE))) {
			fd = _open_with_creation_tracking (_filename, open_flags & ~O_NOATIME, _mask, file_created, creation_path);
		}
#endif
		if (0 > fd) {
			cThrow ("Error opening file '{}': {}"sv, _filename, strerror (errno));
		}

		_FileIdentity opened_identity {};
		if ((0 != (_mode & mWRITE)) || (true == _unlink_on_destruct)) {
			opened_identity = _get_fd_identity (fd);
		}
		try {
			if ((0 != (_mode & mWRITE)) && (true == file_created)) {
				#ifdef OS_WIN
					if (0 != ::_chmod (creation_path.c_str (), _mask)) {
						cThrow ("Unable to set file mode for '{}': {}"sv, _filename, strerror (errno));
					}
				#else
					if (0 != ::fchmod (fd, _mask)) {
						cThrow ("Unable to set file mode for '{}': {}"sv, _filename, strerror (errno));
					}
				#endif // OS_WIN
			}

			if ((true == overwrite_callback_needed) && (false == overwrite_approved) && (false == file_created)) {
				struct stat opened_stat {};
				if ((0 == ::fstat (fd, &opened_stat)) && (true == S_ISREG (opened_stat.st_mode))) {
					if (false == _callback (*this, CallbackAction::OVERWRITE)) {
						cThrow ("Error opening file '{}': File already exists and overwriting is not allowed"sv, _filename);
					}
					overwrite_approved = true;
				}
			}

			if ((true == delayed_truncate) && (false == file_created)) {
				struct stat opened_stat {};
				if (0 != ::fstat (fd, &opened_stat)) {
					cThrow ("Error inspecting file '{}': {}"sv, _filename, strerror (errno));
				}
				if (true == S_ISREG (opened_stat.st_mode)) {
					#ifdef OS_WIN
						if (0 != ::_chsize_s (fd, 0)) {
							cThrow ("Error truncating file '{}': {}"sv, _filename, strerror (errno));
						}
					#else
						if (0 != ::ftruncate (fd, 0)) {
							cThrow ("Error truncating file '{}': {}"sv, _filename, strerror (errno));
						}
					#endif // OS_WIN
				}
			}

			if ((0 != (_mode & mWRITE)) || (true == _unlink_on_destruct)) {
				_opened_path_device = opened_identity.device;
				_opened_path_inode = opened_identity.inode;
				_opened_path_identity_valid = opened_identity.valid;
			}
			_publication_failed = false;
			_fd = fd;

			if (_mode & mAPPEND) {
				seek (0, SEEK::END);
				P::debug_print ("ShFile {}: APPEND"sv, _filename);
			}
			else {
				P::debug_print ("ShFile {}: OPEN {}"sv, _filename, (_mode & mWRITE) ? "READ-WRITE"sv : "READ-ONLY"sv);
			}

			if (nullptr != _callback) {
				_callback (*this, CallbackAction::OPEN);
			}
		}
		catch (...) {
			_fd = -1;
			_opened_path_identity_valid = false;
			_lock_owned = false;
			(void) ::close (fd);
			if (true == file_created) {
				_unlink_matching_path_noexcept (creation_path, opened_identity);
			}
			throw;
		}
	}

	void ShFile::close (const bool ignore_rename_on_close)
	{
		const bool unlink_on_failure {_unlink_on_destruct};
		/* Disarm destruct */
		_unlink_on_destruct = false;
		_lock_owned = false;
		if (_fd >= 0) {
			const int fd = _fd;
			const std::string opened_filename {_filename};
			try {
				P::debug_print ("ShFile {}: CLOSE"sv, _filename);
				if (nullptr != _callback) {
					_callback (*this, CallbackAction::CLOSE);
				}
			}
			catch (...) { /* A notification must not prevent descriptor cleanup. */ }


			const bool publish {(false == ignore_rename_on_close) && (true == has_rename_on_close ())};
			int mode_error {0};
			if ((true == publish) && (false == _publication_failed)) {
				#ifdef OS_WIN
					if (0 != ::_chmod (opened_filename.c_str (), _mask)) {
						mode_error = errno;
					}
				#else
					if (0 != ::fchmod (fd, _mask)) {
						mode_error = errno;
					}
				#endif // OS_WIN
				if (0 != mode_error) {
					_publication_failed = true;
				}
			}

			const int close_ret {::close (fd)};
			const int close_error {(0 == close_ret) ? 0 : errno};
			_fd = -1;

			if (0 != mode_error) {
				_unlink_on_destruct = unlink_on_failure;
				cThrow ("Unable to set file mode for '{}': {}"sv, opened_filename, strerror (mode_error));
			}
			if (0 != close_error) {
				_publication_failed = true;
				_unlink_on_destruct = unlink_on_failure;
				cThrow ("Error closing file '{}': {}"sv, opened_filename, strerror (close_error));
			}
			if ((true == publish) && (true == _publication_failed)) {
				_unlink_on_destruct = unlink_on_failure;
				cThrow ("Refusing to publish failed temporary file '{}'"sv, opened_filename);
			}

			if (true == publish) {
				const std::string publication_filename {_rename_on_close_filename};
				#ifdef OS_WIN
					const BOOL renamed {::MoveFileExA (opened_filename.c_str (), publication_filename.c_str (), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)};
					if (FALSE == renamed) {
						const DWORD rename_error {::GetLastError ()};
						if (nullptr != _callback) {
							try { (void) _callback (*this, CallbackAction::RENAME_FAIL); } catch (...) { }
						}
						_unlink_on_destruct = unlink_on_failure;
						cThrow ("Unable to publish '{}' as '{}': Windows error {}"sv, opened_filename, publication_filename, static_cast<uint64_t> (rename_error));
					}
				#else
					if (0 != ::rename (opened_filename.c_str (), publication_filename.c_str ())) {
						const int rename_error {errno};
						if (nullptr != _callback) {
							try { (void) _callback (*this, CallbackAction::RENAME_FAIL); } catch (...) { }
						}
						_unlink_on_destruct = unlink_on_failure;
						cThrow ("Unable to publish '{}' as '{}': {}"sv, opened_filename, publication_filename, strerror (rename_error));
					}
				#endif // OS_WIN

				if (nullptr != _callback) {
					try { (void) _callback (*this, CallbackAction::RENAME); } catch (...) { }
				}
			}
		}
	}

	void ShFile::sync ([[maybe_unused]] const bool also_metadata)
	{
#ifndef OS_WIN
		if (true == also_metadata) {
			if (::fsync (_fd) == -1) {
				_publication_failed = true;
				cThrow ("Sync error in file '{}': {}"sv, _filename, strerror (errno));
			}
		}
		else {
			if (::fdatasync (_fd) == -1) {
				_publication_failed = true;
				cThrow ("Sync error in file '{}': {}"sv, _filename, strerror (errno));
			}
		}
#endif // OS_WIN
	}

	void ShFile::write (const std::string_view data, const size_t len)
	{
		const size_t to_write = std::min (len, data.size());
		size_t written = 0;

		while (written < to_write) {
			#ifdef OS_WIN
				const unsigned int chunk = static_cast<unsigned int> (std::min<size_t> (to_write - written, UINT_MAX));
				const int ret = ::write (_fd, data.data () + written, chunk);
			#else
				const ssize_t ret = ::write (_fd, data.data () + written, to_write - written);
			#endif // OS_WIN

			if (ret < 0) {
				if (errno == EINTR) {
					continue;
				}
				_publication_failed = true;
				cThrow ("Error writing to file '{}': {}"sv, _filename, strerror (errno));
			}
			if (ret == 0) {
				_publication_failed = true;
				cThrow ("Error writing to file '{}': Not all bytes written"sv, _filename);
			}

			written += static_cast<size_t> (ret);
		}
	}

	void ShFile::write (const std::string_view data)
	{
		write (data, data.size ());
	}

	void ShFile::write (const void *const buf, const size_t len)
	{
		size_t written = 0;

		while (written < len) {
			#ifdef OS_WIN
				const unsigned int chunk = static_cast<unsigned int> (std::min<size_t> (len - written, UINT_MAX));
				const int ret = ::write (_fd, reinterpret_cast<const uint8_t *> (buf) + written, chunk);
			#else
				const ssize_t ret = ::write (_fd, reinterpret_cast<const uint8_t *> (buf) + written, len - written);
			#endif // OS_WIN

			if (ret < 0) {
				if (errno == EINTR) {
					continue;
				}
				_publication_failed = true;
				cThrow ("Error writing to file '{}': {}"sv, _filename, strerror (errno));
			}
			if (ret == 0) {
				_publication_failed = true;
				cThrow ("Error writing to file '{}': Not all bytes were written"sv, _filename);
			}

			written += static_cast<size_t> (ret);
		}
	}

	void ShFile::write (const void *const buf)
	{
		write (buf, ::strlen (reinterpret_cast<const char *>(buf)));
	}

	void ShFile::write (const uint8_t val)
	{
		write (&val, 1);
	}

	void ShFile::write (const char val)
	{
		write (&val, 1);
	}

	bool ShFile::read (std::string &data, const size_t len, const bool thr_eof)
	{
		if (HEDLEY_UNLIKELY (len > SSIZE_MAX)) {
			cThrow ("Error reading from file '{}': Too many bytes requested"sv, _filename);
		}

		data.resize (0);
		data.resize (len);
		if (HEDLEY_UNLIKELY (data.capacity () < len)) {
			cThrow ("Error reading from file '{}': Unable to allocate buffer"sv, _filename);
		}

		/* Note: Since C++11, std::string::data memory must be continuous */
		/* Note: Since C++17, std::string::data memory isn't const */
		size_t read_total = 0;

		while (read_total < len) {
			#ifdef OS_WIN
				const unsigned int chunk = static_cast<unsigned int> (std::min<size_t> (len - read_total, UINT_MAX));
				const int ret = ::read (_fd, data.data () + read_total, chunk);
			#else
				const ssize_t ret = ::read (_fd, data.data () + read_total, len - read_total);
			#endif // OS_WIN

			if (ret < 0) {
				if (errno == EINTR) {
					continue;
				}
				cThrow ("Error reading from file '{}': {}"sv, _filename, strerror (errno));
			}
			else if (0 == ret) {
				if (0 == read_total && false == thr_eof) {
					data.resize (0);
					return false;
				}
				if (0 == read_total) {
					cThrow ("Error reading from file '{}': EOF"sv, _filename);
				}
				cThrow ("Error reading from file '{}': Not enough bytes, requested = {}, read = {}"sv, _filename, len, read_total);
			}

			read_total += static_cast<size_t> (ret);
		}

		return true;
	}

	std::string ShFile::read (const size_t len, const bool thr_eof)
	{
		std::string data;
		read (data, len, thr_eof);
		return data;
	}

	bool ShFile::read (void *const buf, const size_t len, const bool thr_eof)
	{
		if (HEDLEY_UNLIKELY (len > SSIZE_MAX)) {
			cThrow ("Error reading from file '{}': Too many bytes requested"sv, _filename);
		}

		size_t read_total = 0;

		while (read_total < len) {
			#ifdef OS_WIN
				const unsigned int chunk = static_cast<unsigned int> (std::min<size_t> (len - read_total, UINT_MAX));
				const int ret = ::read (_fd, reinterpret_cast<uint8_t *> (buf) + read_total, chunk);
			#else
				const ssize_t ret = ::read (_fd, reinterpret_cast<uint8_t *> (buf) + read_total, len - read_total);
			#endif // OS_WIN

			if (ret < 0) {
				if (errno == EINTR) {
					continue;
				}
				cThrow ("Error reading from file '{}': {}"sv, _filename, strerror (errno));
			}
			else if (0 == ret) {
				if (0 == read_total && false == thr_eof) {
					return false;
				}
				if (0 == read_total) {
					cThrow ("Error reading from file '{}': EOF"sv, _filename);
				}
				cThrow ("Error reading from file '{}': Not enough bytes, requested = {}, read = {}"sv, _filename, len, read_total);
			}

			read_total += static_cast<size_t> (ret);
		}

		return true;
	}

	uint8_t ShFile::read (void)
	{
		uint8_t buf[1];
		if (read (buf, 1) == false) {
			cThrow ("Error reading from file '{}': EOF"sv, _filename);
		}
		return buf[0];
	}

	void ShFile::read_whole_file (std::string &data, const size_t max_len)
	{
		seek (0, SEEK::SET);
		const uint64_t file_sze = static_cast<uint64_t> (get_file_size ());
		read (data, std::min (static_cast<uint64_t> (max_len), file_sze));
	}

	std::string ShFile::read_whole_file (const size_t max_len)
	{
		std::string out;
		read_whole_file (out, max_len);
		return out;
	}

	void ShFile::read_whole_file (void *const data, const size_t max_len)
	{
		seek (0, SEEK::SET);
		const uint64_t file_sze = static_cast<uint64_t> (get_file_size ());
		read (data, std::min (static_cast<uint64_t> (max_len), file_sze));
	}

	void ShFile::dump_in_c_format (const std::string_view varname, const size_t len, DumpCFormatElementCallback callback, const size_t per_line, const bool add_len)
	{
		try {
			if (0 == per_line) {
				cThrow ("C-format elements per line must be greater than zero"sv);
			}
			if (true == add_len) {
				print ("{}[{}] = {{"sv, varname, len);
			}
			else {
				print ("{} = {{"sv, varname);
			}

			for (size_t pos = 0; (pos < len); ++pos) {
				if (0 == (pos % per_line)) {
					write ("\n\t"sv);
				}
				else {
					write (' ');
				}
				write (callback (pos));
				write (',');
			}
			write ("\n};\n"sv);
		}
		catch (...) {
			mark_publication_failed ();
			throw;
		}
	}

	void ShFile::dump_in_c_format (const std::string_view varname, const void *const data, const size_t len, const size_t per_line, const bool add_len)
	{
		dump_in_c_format (varname, len, [&data](const size_t pos) -> std::string {
			return fmt::format ("{:#04x}"sv, reinterpret_cast<const uint8_t *>(data)[pos]);
		}, per_line, add_len);
	}

	void ShFile::dump_in_c_format (const std::string_view varname, const std::string_view data, const size_t per_line, const bool add_len)
	{
		dump_in_c_format (varname, data.size (), [&data](const size_t pos) -> std::string {
			return fmt::format ("{:#04x}"sv, static_cast<uint8_t> (data.at (pos)));
		}, per_line, add_len);
	}

	void ShFile::dump_json (const nlohmann::json &data, const bool pretty)
	{
		try {
			if (true == pretty) {
				write (data.dump (1, '\t'));
			}
			else {
				write (data.dump ());
			}
		}
		catch (...) {
			mark_publication_failed ();
			throw;
		}
	}

	void ShFile::read_json (nlohmann::json &data, const bool from_file_start)
	{
		const off64_t original_pos = tell ();
		const int duplicate_fd = ::dup (_fd);
		if (duplicate_fd < 0) {
			cThrow ("Error duplicating file for reading: {}"sv, strerror (errno));
		}

		using FilePtr = std::unique_ptr<FILE, int (*)(FILE *)>;
		FILE *const naked_file = ::fdopen (duplicate_fd, "rb");
		if (nullptr == naked_file) {
			const int saved_errno = errno;
			::close (duplicate_fd);
			cThrow ("Error opening file for reading: {}"sv, strerror (saved_errno));
		}
		FilePtr file (naked_file, ::fclose);

		const off64_t parse_pos = (true == from_file_start) ? 0 : original_pos;
		try {
			#ifdef OS_WIN
				if (::_fseeki64 (file.get (), static_cast<__int64>(parse_pos), SEEK_SET) != 0) {
					cThrow ("Error seeking in file"sv);
				}
			#else
				if (::fseeko (file.get (), static_cast<off_t>(parse_pos), SEEK_SET) != 0) {
					cThrow ("Error seeking in file"sv);
				}
			#endif // OS_WIN

			data = nlohmann::json::parse (file.get (), nullptr, true, true);
		}
		catch (const std::exception &e) {
			try { seek (original_pos, SEEK::SET); } catch (...) { }
			cThrow ("Error parsing JSON: {}"sv, e.what ());
		}
		catch (...) {
			try { seek (original_pos, SEEK::SET); } catch (...) { }
			throw;
		}

		#ifdef OS_WIN
			const __int64 new_pos = ::_ftelli64 (file.get ());
			if (new_pos < 0) {
				try { seek (original_pos, SEEK::SET); } catch (...) { }
				cThrow ("Error telling position in file"sv);
			}
		#else
			const off_t new_pos = ::ftello (file.get ());
			if (new_pos < 0) {
				try { seek (original_pos, SEEK::SET); } catch (...) { }
				cThrow ("Error telling position in file"sv);
			}
		#endif // OS_WIN

		file.reset ();
		seek (static_cast<off64_t>(new_pos), SEEK::SET);
	}

	nlohmann::json ShFile::read_json (const bool from_file_start)
	{
		nlohmann::json data;
		read_json (data, from_file_start);
		return data;
	}

	bool ShFile::has_file_name (void) const noexcept
	{
		return (_filename.empty () == false);
	}

	void ShFile::set_file_name (const std::string_view filename, const uint8_t mode)
	{
		set_file_name (filename);
		_mode = mode;
	}

	void ShFile::set_file_name (const std::string_view filename)
	{
		if (is_opened () == true) {
			cThrow ("File is already opened"sv);
		}
		if (0 != _filename.compare (filename)) {
			_opened_path_identity_valid = false;
		}
		_filename.assign (filename);
	}

	bool ShFile::has_rename_on_close (void) const noexcept
	{
		return (_rename_on_close_filename.empty () == false);
	}

	void ShFile::set_rename_on_close_file_name (const std::string_view filename)
	{
		_rename_on_close_filename.assign (filename);
	}

	void ShFile::disable_rename_on_close (void)
	{
		_rename_on_close_filename.clear ();
	}

	void ShFile::set_mode (const uint8_t mode)
	{
		if (is_opened () == true) {
			cThrow ("File is already opened"sv);
		}
		_mode = mode;
	}

	void ShFile::set_mode_read (void)
	{
		set_mode (mREAD);
	}

	void ShFile::set_mode_write (void)
	{
		set_mode (mWRITE);
	}

	uint8_t ShFile::get_mode (void) const noexcept
	{
		return _mode;
	}

	void ShFile::set_mask (const mode_t mask)
	{
		if (is_opened () == true) {
			cThrow ("File is already opened"sv);
		}
		_mask = mask;
	}

	mode_t ShFile::get_mask (void) const noexcept
	{
		return _mask;
	}

	off64_t ShFile::seek (const off64_t offset, const SEEK whence)
	{
		off64_t ret = 0;
		switch (whence) {
			case SEEK::SET:
				ret = ::lseek64 (_fd, offset, SEEK_SET);
				break;

			case SEEK::CUR:
				ret = ::lseek64 (_fd, offset, SEEK_CUR);
				break;

			case SEEK::END:
				ret = ::lseek64 (_fd, offset, SEEK_END);
				break;
		}

		if (ret == static_cast<off64_t>(-1)) {
			cThrow ("Seek error in file '{}': {}"sv, _filename, strerror (errno));
		}

		return ret;
	}

	off64_t ShFile::tell (void)
	{
		return seek (0, SEEK::CUR);
	}

	void ShFile::rewind (void)
	{
		seek (0, SEEK::SET);
	}

	void ShFile::unlink (const bool also_rename_on_close_file)
	{
		close (true);

		if (has_file_name () == true) {
			if (nullptr != _callback) {
				_callback (*this, CallbackAction::UNLINK);
			}

			const int ret = ::unlink (_filename.c_str ());
			if (ret != 0) {
				if (ENOENT != errno) {
					cThrow ("Unable to unlink '{}': {}"sv, _filename, strerror (errno));
				}
			}
		}

		if (true == also_rename_on_close_file && has_rename_on_close () == true) {
			if (nullptr != _callback) {
				_callback (*this, CallbackAction::UNLINK_RENAME);
			}

			const int ret = ::unlink (_rename_on_close_filename.c_str ());
			if (ret != 0) {
				if (ENOENT != errno) {
					cThrow ("Unable to unlink '{}': {}"sv, _rename_on_close_filename, strerror (errno));
				}
			}
		}
	}

	void ShFile::lock (void)
	{
		if (is_opened () == false) {
			cThrow ("File is not opened"sv);
		}
		if (true == _lock_owned) {
			return;
		}

#ifdef OS_WIN
		HANDLE hfile = reinterpret_cast<HANDLE> (_get_osfhandle (_fd));
		if (hfile == INVALID_HANDLE_VALUE) {
			cThrow ("Lock failed in file '{}': {}"sv, _filename, strerror (errno));
		}

		OVERLAPPED ovl {};
		const BOOL ret = ::LockFileEx (hfile, LOCKFILE_EXCLUSIVE_LOCK, 0, MAXDWORD, MAXDWORD, &ovl);
		if (ret == FALSE) {
			cThrow ("Lock failed in file '{}': {}"sv, _filename, static_cast<int> (::GetLastError ()));
		}
#else
		if (::flock (_fd, LOCK_EX) != 0) {
			cThrow ("Lock failed in file '{}': {}"sv, _filename, strerror (errno));
		}
#endif // OS_WIN

		_lock_owned = true;
	}

	bool ShFile::try_lock (void)
	{
		if (is_opened () == false) {
			cThrow ("File is not opened"sv);
		}
		if (true == _lock_owned) {
			return true;
		}

#ifdef OS_WIN
		HANDLE hfile = reinterpret_cast<HANDLE> (_get_osfhandle (_fd));
		if (hfile == INVALID_HANDLE_VALUE) {
			cThrow ("Try-lock failed in file '{}': {}"sv, _filename, strerror (errno));
		}

		OVERLAPPED ovl {};
		const BOOL ret = ::LockFileEx (hfile, LOCKFILE_EXCLUSIVE_LOCK | LOCKFILE_FAIL_IMMEDIATELY, 0, MAXDWORD, MAXDWORD, &ovl);
		if (ret == FALSE) {
			const DWORD err = ::GetLastError ();
			if (err == ERROR_LOCK_VIOLATION || err == ERROR_IO_PENDING) {
				return false;
			}
			cThrow ("Try-lock failed in file '{}': {}"sv, _filename, static_cast<int> (err));
		}
		_lock_owned = true;
		return true;
#else
		if (::flock (_fd, LOCK_EX | LOCK_NB) != 0) {
			if (errno == EWOULDBLOCK) {
				return false;
			}
			cThrow ("Try-lock failed in file '{}': {}"sv, _filename, strerror (errno));
		}
		_lock_owned = true;
		return true;
#endif // OS_WIN
	}

	void ShFile::unlock (void)
	{
		if (is_opened () == false) {
			return;
		}
		if (false == _lock_owned) {
			return;
		}

#ifdef OS_WIN
		HANDLE hfile = reinterpret_cast<HANDLE> (_get_osfhandle (_fd));
		if (hfile == INVALID_HANDLE_VALUE) {
			cThrow ("Unlock failed in file '{}': {}"sv, _filename, strerror (errno));
		}

		OVERLAPPED ovl {};
		const BOOL ret = ::UnlockFileEx (hfile, 0, MAXDWORD, MAXDWORD, &ovl);
		if (ret == FALSE) {
			cThrow ("Unlock failed in file '{}': {}"sv, _filename, static_cast<int> (::GetLastError ()));
		}
#else
		if (::flock (_fd, LOCK_UN) != 0) {
			cThrow ("Unlock failed in file '{}': {}"sv, _filename, strerror (errno));
		}
#endif // OS_WIN

		_lock_owned = false;
	}

	void ShFile::touch (void)
	{
		if (has_file_name () == false) {
			cThrow ("Filename is not set"sv);
		}

		const std::string_view target_filename = ((is_opened () == false) && (has_rename_on_close () == true)) ? std::string_view (_rename_on_close_filename) : std::string_view (_filename);
		const std::string target_filename_str (target_filename);
		int flags {O_WRONLY | O_CREAT};
#ifdef O_NONBLOCK
		flags |= O_NONBLOCK;
#endif // O_NONBLOCK
#ifdef O_NOCTTY
		flags |= O_NOCTTY;
#endif // O_NOCTTY

		bool file_created {false};
		std::string creation_path;
		const int fd {_open_with_creation_tracking (target_filename_str, flags, _mask, file_created, creation_path)};
		if (fd < 0) {
			cThrow ("Touch failed for '{}': {}"sv, target_filename, strerror (errno));
		}

		const _FileIdentity opened_identity {_get_fd_identity (fd)};
		if (true == file_created) {
			#ifdef OS_WIN
				if (::_chmod (target_filename_str.c_str (), _mask) != 0) {
					const int mode_error {errno};
					::close (fd);
					if (true == opened_identity.valid) {
						_unlink_matching_path_noexcept (creation_path, opened_identity);
					}
					cThrow ("Touch failed for '{}': {}"sv, target_filename, strerror (mode_error));
				}
			#else
				if (::fchmod (fd, _mask) != 0) {
					const int mode_error {errno};
					::close (fd);
					if (true == opened_identity.valid) {
						_unlink_matching_path_noexcept (creation_path, opened_identity);
					}
					cThrow ("Touch failed for '{}': {}"sv, target_filename, strerror (mode_error));
				}
			#endif // OS_WIN
		}

#ifndef OS_WIN
		const int ret = ::futimens (fd, nullptr);
		if (ret < 0) {
			const int time_error {errno};
			::close (fd);
			if ((true == file_created) && (true == opened_identity.valid)) {
				_unlink_matching_path_noexcept (creation_path, opened_identity);
			}
			cThrow ("Touch failed for '{}': {}"sv, target_filename, strerror (time_error));
		}
#endif // OS_WIN

		if (0 != ::close (fd)) {
			const int close_error {errno};
			if ((true == file_created) && (true == opened_identity.valid)) {
				_unlink_matching_path_noexcept (creation_path, opened_identity);
			}
			cThrow ("Touch close failed for '{}': {}"sv, target_filename, strerror (close_error));
		}
	}

	void ShFile::set_file_times (const time_t atime, const time_t mtime)
	{
		if (has_file_name () == false) {
			cThrow ("Filename is not set"sv);
		}

		const std::string_view target_filename = ((is_opened () == false) && (has_rename_on_close () == true)) ? std::string_view (_rename_on_close_filename) : std::string_view (_filename);

#ifdef OS_WIN
		const __time64_t atime64 = static_cast<__time64_t> (atime);
		const __time64_t mtime64 = static_cast<__time64_t> (mtime);

		if (is_opened () == true) {
			struct __utimbuf64 times;
			times.actime = atime64;
			times.modtime = mtime64;

			if (::_futime64 (_fd, &times) != 0) {
				cThrow ("Set mtime failed in file '{}': {}"sv, _filename, strerror (errno));
			}
		}
		else {
			struct __utimbuf64 times;
			times.actime = atime64;
			times.modtime = mtime64;

			if (::_utime64 (std::string (target_filename).c_str (), &times) != 0) {
				cThrow ("Set mtime failed in file '{}': {}"sv, target_filename, strerror (errno));
			}
		}
#else
		timespec times[2];
		times[0].tv_sec = atime;
		times[0].tv_nsec = 0;
		times[1].tv_sec = mtime;
		times[1].tv_nsec = 0;

		if (is_opened () == true) {
			if (::futimens (_fd, times) != 0) {
				cThrow ("Set mtime failed in file '{}': {}"sv, _filename, strerror (errno));
			}
		}
		else {
			if (::utimensat (AT_FDCWD, std::string (target_filename).c_str (), times, 0) != 0) {
				cThrow ("Set mtime failed in file '{}': {}"sv, target_filename, strerror (errno));
			}
		}
#endif // OS_WIN
	}

	void ShFile::set_file_mtime (const time_t mtime)
	{
		set_file_times (mtime, mtime);
	}

	struct stat ShFile::get_stat (void) const
	{
		struct stat ret;

		if (is_opened () == true) {
			if (::fstat (_fd, &ret) == -1) {
				cThrow ("Stat error in file '{}': {}"sv, _filename, strerror (errno));
			}
		}
		else {
			if (_filename.empty () == true) {
				cThrow ("Filename is not set"sv);
			}

			const std::string_view target_filename = (has_rename_on_close () == true) ? std::string_view (_rename_on_close_filename) : std::string_view (_filename);

			if (::stat (std::string (target_filename).c_str (), &ret) == -1) {
				cThrow ("Stat error in file '{}': {}"sv, target_filename, strerror (errno));
			}
		}

		return ret;
	}

	off64_t ShFile::get_file_size (void) const
	{
		struct stat st = get_stat ();
		return st.st_size;
	}

	time_t ShFile::get_file_mtime (void) const
	{
		struct stat st = get_stat ();
		return st.st_mtime;
	}

	int ShFile::get_file_descriptor (void) const noexcept
	{
		return _fd;
	}

	bool ShFile::is_opened (void) const noexcept
	{
		return (_fd >= 0);
	}
}
