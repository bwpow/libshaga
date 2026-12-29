/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#pragma once

#include "common.h"

/* Warning! These functions don't check for anything, so can cause memory corruption. Make sure these is enough data/space available in the buffers! */

namespace shaga::BIN {
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Big endian static inline functions  /////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	static inline void _be_from_uint8 (const uint8_t val, void *const buf) noexcept
	{
		::memcpy (reinterpret_cast<char *>(buf), &val, sizeof (uint8_t));
	}

	static inline void _be_from_uint8 (const uint8_t val, void *const buf, size_t &pos) noexcept
	{
		::memcpy (reinterpret_cast<char *>(buf) + pos, &val, sizeof (uint8_t));
		pos += sizeof (uint8_t);
	}

	static inline void _be_from_uint16 (uint16_t val, void *const buf) noexcept
	{
		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP16 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf), &val, sizeof (uint16_t));
	}

	static inline void _be_from_uint16 (uint16_t val, void *const buf, size_t &pos) noexcept
	{
		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP16 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf) + pos, &val, sizeof (uint16_t));
		pos += sizeof (uint16_t);
	}

	static inline void _be_from_uint32 (uint32_t val, void *const buf) noexcept
	{
		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP32 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf), &val, sizeof (uint32_t));
	}

	static inline void _be_from_uint32 (uint32_t val, void *const buf, size_t &pos) noexcept
	{
		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP32 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf) + pos, &val, sizeof (uint32_t));
		pos += sizeof (uint32_t);
	}

	static inline void _be_from_uint64 (uint64_t val, void *const buf) noexcept
	{
		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP64 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf), &val, sizeof (uint64_t));
	}

	static inline void _be_from_uint64 (uint64_t val, void *const buf, size_t &pos) noexcept
	{
		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP64 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf) + pos, &val, sizeof (uint64_t));
		pos += sizeof (uint64_t);
	}

	static inline void _be_to_uint8 (uint8_t &val, const void *const buf, size_t &pos) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint8_t));
		pos += sizeof (uint8_t);
	}

	static inline uint8_t _be_to_uint8 (const void *const buf, size_t &pos) noexcept
	{
		uint8_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint8_t));
		pos += sizeof (uint8_t);

		return val;
	}

	static inline void _be_to_uint8 (uint8_t &val, const void *const buf) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint8_t));
	}

	static inline uint8_t _be_to_uint8 (const void *const buf) noexcept
	{
		uint8_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint8_t));

		return val;
	}

	static inline void _be_to_uint16 (uint16_t &val, const void *const buf, size_t &pos) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint16_t));
		pos += sizeof (uint16_t);

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP16 (val);
		ENDIAN_END
	}

	static inline uint16_t _be_to_uint16 (const void *const buf, size_t &pos) noexcept
	{
		uint16_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint16_t));
		pos += sizeof (uint16_t);

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP16 (val);
		ENDIAN_END

		return val;
	}

	static inline void _be_to_uint16 (uint16_t &val, const void *const buf) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint16_t));

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP16 (val);
		ENDIAN_END
	}

	static inline uint16_t _be_to_uint16 (const void *const buf) noexcept
	{
		uint16_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint16_t));

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP16 (val);
		ENDIAN_END

		return val;
	}

	static inline void _be_to_uint32 (uint32_t &val, const void *const buf, size_t &pos) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint32_t));
		pos += sizeof (uint32_t);

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP32 (val);
		ENDIAN_END
	}

	static inline uint32_t _be_to_uint32 (const void *const buf, size_t &pos) noexcept
	{
		uint32_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint32_t));
		pos += sizeof (uint32_t);

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP32 (val);
		ENDIAN_END

		return val;
	}

	static inline void _be_to_uint32 (uint32_t &val, const void *const buf) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint32_t));

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP32 (val);
		ENDIAN_END
	}

	static inline uint32_t _be_to_uint32 (const void *const buf) noexcept
	{
		uint32_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint32_t));

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP32 (val);
		ENDIAN_END

		return val;
	}

	static inline void _be_to_uint64 (uint64_t &val, const void *const buf, size_t &pos) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint64_t));
		pos += sizeof (uint64_t);

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP64 (val);
		ENDIAN_END
	}

	static inline uint64_t _be_to_uint64 (const void *const buf, size_t &pos) noexcept
	{
		uint64_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint64_t));
		pos += sizeof (uint64_t);

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP64 (val);
		ENDIAN_END

		return val;
	}

	static inline void _be_to_uint64 (uint64_t &val, const void *const buf) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint64_t));

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP64 (val);
		ENDIAN_END
	}

	static inline uint64_t _be_to_uint64 (const void *const buf) noexcept
	{
		uint64_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint64_t));

		ENDIAN_IS_LITTLE
		ENDIAN_BSWAP64 (val);
		ENDIAN_END

		return val;
	}

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Little endian static inline functions  //////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	static inline void _from_uint8 (const uint8_t val, void *const buf) noexcept
	{
		::memcpy (reinterpret_cast<char *>(buf), &val, sizeof (uint8_t));
	}

	static inline void _from_uint8 (const uint8_t val, void *const buf, size_t &pos) noexcept
	{
		::memcpy (reinterpret_cast<char *>(buf) + pos, &val, sizeof (uint8_t));
		pos += sizeof (uint8_t);
	}

	static inline void _from_uint16 (uint16_t val, void *const buf) noexcept
	{
		ENDIAN_IS_BIG
		ENDIAN_BSWAP16 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf), &val, sizeof (uint16_t));
	}

	static inline void _from_uint16 (uint16_t val, void *const buf, size_t &pos) noexcept
	{
		ENDIAN_IS_BIG
		ENDIAN_BSWAP16 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf) + pos, &val, sizeof (uint16_t));
		pos += sizeof (uint16_t);
	}

	static inline void _from_uint32 (uint32_t val, void *const buf) noexcept
	{
		ENDIAN_IS_BIG
		ENDIAN_BSWAP32 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf), &val, sizeof (uint32_t));
	}

	static inline void _from_uint32 (uint32_t val, void *const buf, size_t &pos) noexcept
	{
		ENDIAN_IS_BIG
		ENDIAN_BSWAP32 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf) + pos, &val, sizeof (uint32_t));
		pos += sizeof (uint32_t);
	}

	static inline void _from_uint64 (uint64_t val, void *const buf) noexcept
	{
		ENDIAN_IS_BIG
		ENDIAN_BSWAP64 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf), &val, sizeof (uint64_t));
	}

	static inline void _from_uint64 (uint64_t val, void *const buf, size_t &pos) noexcept
	{
		ENDIAN_IS_BIG
		ENDIAN_BSWAP64 (val);
		ENDIAN_END

		::memcpy (reinterpret_cast<char *>(buf) + pos, &val, sizeof (uint64_t));
		pos += sizeof (uint64_t);
	}

	static inline void _to_uint8 (uint8_t &val, const void *const buf, size_t &pos) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint8_t));
		pos += sizeof (uint8_t);
	}

	static inline uint8_t _to_uint8 (const void *const buf, size_t &pos) noexcept
	{
		uint8_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint8_t));
		pos += sizeof (uint8_t);

		return val;
	}

	static inline void _to_uint8 (uint8_t &val, const void *const buf) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint8_t));
	}

	static inline uint8_t _to_uint8 (const void *const buf) noexcept
	{
		uint8_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint8_t));

		return val;
	}

	static inline void _to_uint16 (uint16_t &val, const void *const buf, size_t &pos) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint16_t));
		pos += sizeof (uint16_t);

		ENDIAN_IS_BIG
		ENDIAN_BSWAP16 (val);
		ENDIAN_END
	}

	static inline uint16_t _to_uint16 (const void *const buf, size_t &pos) noexcept
	{
		uint16_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint16_t));
		pos += sizeof (uint16_t);

		ENDIAN_IS_BIG
		ENDIAN_BSWAP16 (val);
		ENDIAN_END

		return val;
	}

	static inline void _to_uint16 (uint16_t &val, const void *const buf) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint16_t));

		ENDIAN_IS_BIG
		ENDIAN_BSWAP16 (val);
		ENDIAN_END
	}

	static inline uint16_t _to_uint16 (const void *const buf) noexcept
	{
		uint16_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint16_t));

		ENDIAN_IS_BIG
		ENDIAN_BSWAP16 (val);
		ENDIAN_END

		return val;
	}

	static inline uint32_t _to_uint24 (const void *const buf) noexcept
	{
		const auto ptr {reinterpret_cast<const uint8_t *> (buf)};
		return static_cast<uint32_t> (_to_uint16 (ptr)) | (static_cast<uint32_t> (ptr[2]) << 16);
	}

	static inline void _to_uint32 (uint32_t &val, const void *const buf, size_t &pos) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint32_t));
		pos += sizeof (uint32_t);

		ENDIAN_IS_BIG
		ENDIAN_BSWAP32 (val);
		ENDIAN_END
	}

	static inline uint32_t _to_uint32 (const void *const buf, size_t &pos) noexcept
	{
		uint32_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint32_t));
		pos += sizeof (uint32_t);

		ENDIAN_IS_BIG
		ENDIAN_BSWAP32 (val);
		ENDIAN_END

		return val;
	}

	static inline void _to_uint32 (uint32_t &val, const void *const buf) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint32_t));

		ENDIAN_IS_BIG
		ENDIAN_BSWAP32 (val);
		ENDIAN_END
	}

	static inline uint32_t _to_uint32 (const void *const buf) noexcept
	{
		uint32_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint32_t));

		ENDIAN_IS_BIG
		ENDIAN_BSWAP32 (val);
		ENDIAN_END

		return val;
	}

	static inline void _to_uint64 (uint64_t &val, const void *const buf, size_t &pos) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint64_t));
		pos += sizeof (uint64_t);

		ENDIAN_IS_BIG
		ENDIAN_BSWAP64 (val);
		ENDIAN_END
	}

	static inline uint64_t _to_uint64 (const void *const buf, size_t &pos) noexcept
	{
		uint64_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf) + pos, sizeof (uint64_t));
		pos += sizeof (uint64_t);

		ENDIAN_IS_BIG
		ENDIAN_BSWAP64 (val);
		ENDIAN_END

		return val;
	}

	static inline void _to_uint64 (uint64_t &val, const void *const buf) noexcept
	{
		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint64_t));

		ENDIAN_IS_BIG
		ENDIAN_BSWAP64 (val);
		ENDIAN_END
	}

	static inline uint64_t _to_uint64 (const void *const buf) noexcept
	{
		uint64_t val;

		::memcpy (&val, reinterpret_cast<const char *>(buf), sizeof (uint64_t));

		ENDIAN_IS_BIG
		ENDIAN_BSWAP64 (val);
		ENDIAN_END

		return val;
	}

	#ifdef SHAGA_HAS_SPAN
		/* Checked little-endian access. A short buffer leaves all arguments unchanged. */
		template <size_t Extent>
		[[nodiscard]] inline bool _from_uint32 (const uint32_t val, const std::span<uint8_t, Extent> buf, size_t &pos) noexcept
		{
			if ((buf.size () < pos) || (sizeof (val) > buf.size () - pos)) {
				return false;
			}
			_from_uint32 (val, buf.data (), pos);
			return true;
		}

		template <typename Byte, size_t Extent, std::enable_if_t<std::is_same_v<std::remove_const_t<Byte>, uint8_t>, bool> = true>
		[[nodiscard]] inline bool _to_uint32 (uint32_t &val, const std::span<Byte, Extent> buf, size_t &pos) noexcept
		{
			if ((buf.size () < pos) || (sizeof (val) > buf.size () - pos)) {
				return false;
			}
			_to_uint32 (val, buf.data (), pos);
			return true;
		}
	#endif
}
