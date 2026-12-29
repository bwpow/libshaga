/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#pragma once

#include "common.h"

namespace shaga {
	class ShFile {
		public:
			class UnlockGuard {
				private:
					ShFile *_file {nullptr};
					bool _active {true};

				public:
					explicit UnlockGuard (ShFile &file) :
						_file (&file)
					{ }

					~UnlockGuard ()
					{
						if ((true == _active) && (nullptr != _file)) {
							try {
								_file->unlock ();
							}
							catch (...) { }
						}
					}

					UnlockGuard (const UnlockGuard &) = delete;
					UnlockGuard& operator= (const UnlockGuard &) = delete;

					void dismiss (void) noexcept
					{
						_active = false;
					}
			};

			class CloseGuard {
				private:
					ShFile *_file {nullptr};
					bool _ignore_rename_on_close {false};
					bool _active {true};
					int _uncaught_exceptions {0};

				public:
					explicit CloseGuard (ShFile &file, const bool ignore_rename_on_close = false) :
						_file (&file),
						_ignore_rename_on_close (ignore_rename_on_close),
						_uncaught_exceptions (std::uncaught_exceptions ())
					{ }

					~CloseGuard ()
					{
						if (true == _active && nullptr != _file) {
							try {
								const bool unwinding {std::uncaught_exceptions () > _uncaught_exceptions};
								_file->close ((true == _ignore_rename_on_close) || (true == unwinding));
							}
							catch (...) { }
						}
					}

					CloseGuard (const CloseGuard &) = delete;
					CloseGuard& operator= (const CloseGuard &) = delete;

					void dismiss (void) noexcept
					{
						_active = false;
					}
			};

			class UnlinkGuard {
				private:
					ShFile *_file {nullptr};
					bool _also_rename_on_close_file {false};
					bool _active {true};

				public:
					explicit UnlinkGuard (ShFile &file, const bool also_rename_on_close_file = false) :
						_file (&file),
						_also_rename_on_close_file (also_rename_on_close_file)
					{ }

					~UnlinkGuard ()
					{
						if (true == _active && nullptr != _file) {
							try {
								_file->unlink (_also_rename_on_close_file);
							}
							catch (...) { }
						}
					}

					UnlinkGuard (const UnlinkGuard &) = delete;
					UnlinkGuard& operator= (const UnlinkGuard &) = delete;

					void dismiss (void) noexcept
					{
						_active = false;
					}
			};

			enum class CallbackAction {
				OPEN,			/* Right after file is opened */
				CLOSE,			/* Right before file is closed */
				OVERWRITE,		/* */
				UNLINK,			/* Right before unlink */
				UNLINK_RENAME,	/* Right before unlink of rename on close filename */
				RENAME,			/* Right after rename */
				RENAME_FAIL,	/* Right after rename failed */
			};
			/* Reference of calling ShFile and action */
			using ShFileCallback = std::function<bool (ShFile&, const ShFile::CallbackAction)>;

			static constexpr uint8_t mREAD    { 0b00'00'00'01 };
			static constexpr uint8_t mWRITE   { 0b00'00'00'10 };
			static constexpr uint8_t mAPPEND  { 0b00'00'01'00 };
			static constexpr uint8_t mNOCREAT { 0b00'00'10'00 };
			static constexpr uint8_t mSYNC    { 0b00'01'00'00 };
			static constexpr uint8_t mTRUNC   { 0b00'10'00'00 };
			static constexpr uint8_t mEXCL    { 0b01'00'00'00 };

			static constexpr uint8_t mR {mREAD};
			static constexpr uint8_t mW {mWRITE | mTRUNC};
			static constexpr uint8_t mA {mWRITE | mAPPEND};
			static constexpr uint8_t mRW {mREAD | mWRITE};
			static constexpr uint8_t mBRANDNEW {mWRITE | mEXCL};

			enum class SEEK { SET, CUR, END	};

			static constexpr mode_t mask777 { S_IRWXU | S_IRWXG | S_IRWXO };
			static constexpr mode_t mask666 { S_IRUSR | S_IWUSR | S_IRGRP | S_IWGRP | S_IROTH | S_IWOTH };
			static constexpr mode_t mask644 { S_IRUSR | S_IWUSR | S_IRGRP | S_IROTH };
			static constexpr mode_t mask600 { S_IRUSR | S_IWUSR };

	private:
			friend class INI;

			std::string _filename;
			uint8_t _mode {mREAD};
			int _fd {-1};
			mode_t _mask {mask644};
			bool _unlink_on_destruct {false};
			bool _lock_owned {false};
			bool _publication_failed {false};
			bool _opened_path_identity_valid {false};
			uint64_t _opened_path_device {0};
			uint64_t _opened_path_inode {0};
			std::string _rename_on_close_filename;

			ShFileCallback _callback {nullptr};

			void mark_publication_failed (void) noexcept;
			void set_publication_mask (const mode_t mask) noexcept;
			void unlink_opened_path_noexcept (void) noexcept;

		public:
			ShFile (const std::string_view filename, const uint8_t mode = mREAD, const mode_t mask = mask644, const bool do_open = true);
			ShFile ();
			~ShFile ();

			std::unique_ptr<UnlockGuard> create_unlock_guard (void)
			{
				return std::unique_ptr<UnlockGuard> (new UnlockGuard (*this));
			}

			std::unique_ptr<UnlockGuard> get_unlock_guard (void)
			{
				return create_unlock_guard ();
			}

			std::unique_ptr<CloseGuard> create_close_guard (const bool ignore_rename_on_close = false)
			{
				return std::unique_ptr<CloseGuard> (new CloseGuard (*this, ignore_rename_on_close));
			}

			std::unique_ptr<CloseGuard> get_close_guard (const bool ignore_rename_on_close = false)
			{
				return create_close_guard (ignore_rename_on_close);
			}

			std::unique_ptr<UnlinkGuard> create_unlink_guard (const bool also_rename_on_close_file = false)
			{
				return std::unique_ptr<UnlinkGuard> (new UnlinkGuard (*this, also_rename_on_close_file));
			}

			std::unique_ptr<UnlinkGuard> get_unlink_guard (const bool also_rename_on_close_file = false)
			{
				return create_unlink_guard (also_rename_on_close_file);
			}

			/* Disable copy and assignment */
			ShFile (const ShFile &) = delete;
			ShFile& operator= (const ShFile &) = delete;

			/* Unlink file on destructor unless proper call to close() is done. */
			void set_unlink_on_destruct (const bool enable);

			void set_callback (ShFileCallback callback);
			void unset_callback (void);

			void open (void);
			void close (const bool ignore_rename_on_close = false);
			void sync (const bool also_metadata = false);

			/* Write substr of string_view */
			void write (const std::string_view data, const size_t len);

			/* Write string_view */
			void write (const std::string_view data);

			/* Write memory buffer of particular length */
			void write (const void *const buf, const size_t len);

			/* Write C-style string */
			void write (const void *const buf);

			/* Write single character */
			void write (const uint8_t val);
			void write (const char val);

			template <typename... Args>
			void print (const std::string_view format, const Args & ... args)
			{
				try {
					write (fmt::format (fmt::runtime (format), args...));
				}
				catch (...) {
					mark_publication_failed ();
					throw;
				}
			}

			template <typename... Args>
			void format (const std::string_view format, const Args & ... args)
			{
				try {
					write (fmt::format (fmt::runtime (format), args...));
				}
				catch (...) {
					mark_publication_failed ();
					throw;
				}
			}

			bool read (std::string &data, const size_t len, const bool thr_eof = true);
			std::string read (const size_t len, const bool thr_eof = true);
			bool read (void *const buf, const size_t len, const bool thr_eof = true);
			uint8_t read (void);

			void read_whole_file (std::string &data, const size_t max_len = SIZE_MAX);
			std::string read_whole_file (const size_t max_len = SIZE_MAX);
			void read_whole_file (void *const data, const size_t max_len = SIZE_MAX);

			/* This will dump input as valid C array that can be included from C/C++ source. */
			using DumpCFormatElementCallback = std::function<std::string(const size_t pos)>;
			void dump_in_c_format (const std::string_view varname, const size_t len, DumpCFormatElementCallback callback, const size_t per_line = 16, const bool add_len = true);
			void dump_in_c_format (const std::string_view varname, const void *const data, const size_t len, const size_t per_line = 16, const bool add_len = true);
			void dump_in_c_format (const std::string_view varname, const std::string_view data, const size_t per_line = 16, const bool add_len = true);

			/* Write json as string. Pretty will use tabs. */
			void dump_json (const nlohmann::json &data, const bool pretty = false);

			/* Read json from file. */
			void read_json (nlohmann::json &data, const bool from_file_start);
			nlohmann::json read_json (const bool from_file_start);

			bool has_file_name (void) const noexcept;
			void set_file_name (const std::string_view filename, const uint8_t mode);
			void set_file_name (const std::string_view filename);

			template <typename T = std::string_view, SHAGA_TYPE_IS_CLASS(T)>
			SHAGA_STRV auto get_file_name (void) const -> T
			{
				return T (_filename);
			}

			/* Rename file when closing. Useful for using temporary file during write and renaming only when finished. */
			bool has_rename_on_close (void) const noexcept;
			void set_rename_on_close_file_name (const std::string_view filename);
			void disable_rename_on_close (void);

			template <typename T = std::string_view, SHAGA_TYPE_IS_CLASS(T)>
			SHAGA_STRV auto get_rename_on_close_file_name (void) const -> T
			{
				return T (_rename_on_close_filename);
			}

			void set_mode (const uint8_t mode);
			void set_mode_read (void);
			void set_mode_write (void);
			uint8_t get_mode (void) const noexcept;

			void set_mask (const mode_t mask);
			mode_t get_mask (void) const noexcept;

			off64_t seek (const off64_t offset, const SEEK whence = SEEK::SET);
			off64_t tell (void);
			void rewind (void);

			void unlink (const bool also_rename_on_close_file = false);
			void lock (void);
			bool try_lock (void);
			void unlock (void);
			void touch (void);
			void set_file_times (const time_t atime, const time_t mtime);
			void set_file_mtime (const time_t mtime);

			struct stat get_stat (void) const;
			off64_t get_file_size (void) const;
			time_t get_file_mtime (void) const;
			int get_file_descriptor (void) const noexcept;

			bool is_opened (void) const noexcept;
	};
}
