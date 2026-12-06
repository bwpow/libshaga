/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include "shaga/common.h"

#if defined(SHAGA_FULL)
	#if MBEDTLS_VERSION_MAJOR >= 3
		#define SHAGA_MBEDTLS_SHA(function) function
	#else
		#define SHAGA_MBEDTLS_SHA(function) function##_ret
	#endif
#endif

namespace shaga {

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Static functions  ///////////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/* Result size in bytes */
	HEDLEY_WARN_UNUSED_RESULT static inline size_t _get_digest_result_size (const ReDataConfig::DIGEST digest)
	{
		switch (digest) {
			case ReDataConfig::DIGEST::NONE: return (0);

			case ReDataConfig::DIGEST::CRC8: return (1);
			case ReDataConfig::DIGEST::CRC32: return (4);
			case ReDataConfig::DIGEST::CRC64: return (8);

			case ReDataConfig::DIGEST::SHA256: return (32);
			case ReDataConfig::DIGEST::SHA512: return (64);

			case ReDataConfig::DIGEST::HMAC_SHA256: return (32);
			case ReDataConfig::DIGEST::HMAC_SHA512: return (64);

			case ReDataConfig::DIGEST::HALFSIPHASH24_32: return (4);
			case ReDataConfig::DIGEST::HALFSIPHASH24_64: return (8);
			case ReDataConfig::DIGEST::HALFSIPHASH48_32: return (4);
			case ReDataConfig::DIGEST::HALFSIPHASH48_64: return (8);

			case ReDataConfig::DIGEST::SIPHASH24_64: return (8);
			case ReDataConfig::DIGEST::SIPHASH24_128: return (16);
			case ReDataConfig::DIGEST::SIPHASH48_64: return (8);
			case ReDataConfig::DIGEST::SIPHASH48_128: return (16);

			case ReDataConfig::DIGEST::_MAX: break;
		}
		cThrow ("Unsupported digest"sv);
	}

	/* Key size in bytes */
	HEDLEY_WARN_UNUSED_RESULT static inline size_t _get_digest_hmac_key_size (const ReDataConfig::DIGEST digest)
	{
		switch (digest) {
			case ReDataConfig::DIGEST::NONE:
			case ReDataConfig::DIGEST::CRC8:
			case ReDataConfig::DIGEST::CRC32:
			case ReDataConfig::DIGEST::CRC64:
			case ReDataConfig::DIGEST::SHA256:
			case ReDataConfig::DIGEST::SHA512:
				return 0;

			case ReDataConfig::DIGEST::HMAC_SHA256:
				return 64;

			case ReDataConfig::DIGEST::HMAC_SHA512:
				return 128;

			case ReDataConfig::DIGEST::HALFSIPHASH24_32:
			case ReDataConfig::DIGEST::HALFSIPHASH24_64:
			case ReDataConfig::DIGEST::HALFSIPHASH48_32:
			case ReDataConfig::DIGEST::HALFSIPHASH48_64:
				return 8;

			case ReDataConfig::DIGEST::SIPHASH24_64:
			case ReDataConfig::DIGEST::SIPHASH24_128:
			case ReDataConfig::DIGEST::SIPHASH48_64:
			case ReDataConfig::DIGEST::SIPHASH48_128:
				return 16;

			case ReDataConfig::DIGEST::_MAX: break;
		}
		cThrow ("Unsupported digest"sv);
	}


	HEDLEY_WARN_UNUSED_RESULT static inline ReDataConfig::DIGEST_HMAC_TYPE _get_digest_hmac_type (const ReDataConfig::DIGEST digest)
	{
		switch (digest) {
			case ReDataConfig::DIGEST::NONE:
			case ReDataConfig::DIGEST::CRC8:
			case ReDataConfig::DIGEST::CRC32:
			case ReDataConfig::DIGEST::CRC64:
			case ReDataConfig::DIGEST::SHA256:
			case ReDataConfig::DIGEST::SHA512:
				return ReDataConfig::DIGEST_HMAC_TYPE::NONE;

			case ReDataConfig::DIGEST::HMAC_SHA256:
			case ReDataConfig::DIGEST::HMAC_SHA512:
				return ReDataConfig::DIGEST_HMAC_TYPE::TYPICAL;

			case ReDataConfig::DIGEST::HALFSIPHASH24_32:
			case ReDataConfig::DIGEST::HALFSIPHASH24_64:
			case ReDataConfig::DIGEST::HALFSIPHASH48_32:
			case ReDataConfig::DIGEST::HALFSIPHASH48_64:
				return ReDataConfig::DIGEST_HMAC_TYPE::HALFSIPHASH;

			case ReDataConfig::DIGEST::SIPHASH24_64:
			case ReDataConfig::DIGEST::SIPHASH24_128:
			case ReDataConfig::DIGEST::SIPHASH48_64:
			case ReDataConfig::DIGEST::SIPHASH48_128:
				return ReDataConfig::DIGEST_HMAC_TYPE::SIPHASH;

			case ReDataConfig::DIGEST::_MAX: break;
		}
		cThrow ("Unsupported digest"sv);
	}

	static inline void _calc_crc8 (const std::string_view plain, [[maybe_unused]] ReDataConfig::DigestCache &cache, std::string &out)
	{
		out.resize (sizeof (uint8_t));
		BIN::_from_uint8 (CRC::crc8_dallas (plain.data (), plain.size ()), out.data ());
	}

	static inline void _calc_crc32 (const std::string_view plain, [[maybe_unused]] ReDataConfig::DigestCache &cache, std::string &out)
	{
		out.resize (sizeof (uint32_t));
		BIN::_from_uint32 (CRC::crc32c (plain.data (), plain.size ()), out.data ());
	}

	static inline void _calc_crc64 (const std::string_view plain, [[maybe_unused]] ReDataConfig::DigestCache &cache, std::string &out)
	{
		out.resize (sizeof (uint64_t));
		BIN::_from_uint64 (CRC::crc64 (plain.data (), plain.size ()), out.data ());
	}

	static inline void _calc_sha256 ([[maybe_unused]] const std::string_view plain, [[maybe_unused]] ReDataConfig::DigestCache &cache, [[maybe_unused]] std::string &out)
	{
#ifdef SHAGA_FULL
		const size_t sze = _get_digest_result_size (ReDataConfig::DIGEST::SHA256);
		out.resize (sze);
		const int ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256) (
			reinterpret_cast<const uint8_t *> (plain.data ()),
			plain.size (),
			reinterpret_cast<uint8_t *> (out.data ()),
			0);

		if (0 != ret) {
			cThrow ("SHA-256 failed"sv);
		}
#else
		cThrow ("Digest is not supported in lite version"sv);
#endif // SHAGA_FULL
	}

	static inline void _calc_sha512 ([[maybe_unused]] const std::string_view plain, [[maybe_unused]] ReDataConfig::DigestCache &cache, [[maybe_unused]] std::string &out)
	{
#ifdef SHAGA_FULL
		const size_t sze = _get_digest_result_size (ReDataConfig::DIGEST::SHA512);
		out.resize (sze);
		const int ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512) (
			reinterpret_cast<const uint8_t *> (plain.data ()),
			plain.size (),
			reinterpret_cast<uint8_t *> (out.data ()),
			0);

		if (0 != ret) {
			cThrow ("SHA-512 failed"sv);
		}

#else
		cThrow ("Digest is not supported in lite version"sv);
#endif // SHAGA_FULL
	}

#define SIPHASH_DATA reinterpret_cast<const uint8_t *>(plain.data ())
#define SIPHASH_DATA_SIZE plain.size ()
#define SIPHASH_PARAMS const std::string_view plain, ReDataConfig::DigestCache &cache

#define SIPHASH_BEGIN_KEYS \
	uint64_t vv0 = 0x736f6d6570736575ULL ^ cache.siphash_k0;				\
	uint64_t vv1 = 0x646f72616e646f6dULL ^ cache.siphash_k1;				\
	uint64_t vv2 = 0x6c7967656e657261ULL ^ cache.siphash_k0;				\
	uint64_t vv3 = 0x7465646279746573ULL ^ cache.siphash_k1;

#include "shaga/internal_siphash.h"

#undef SIPHASH_BEGIN_KEYS
#undef SIPHASH_PARAMS
#undef SIPHASH_DATA_SIZE
#undef SIPHASH_DATA


#define HALFSIPHASH_DATA reinterpret_cast<const uint8_t *>(plain.data ())
#define HALFSIPHASH_DATA_SIZE plain.size ()
#define HALFSIPHASH_PARAMS const std::string_view plain, ReDataConfig::DigestCache &cache

#define HALFSIPHASH_BEGIN_KEYS \
	uint32_t vv0 = cache.halfsiphash_k0;				\
	uint32_t vv1 = cache.halfsiphash_k1;				\
	uint32_t vv2 = 0x6c796765 ^ cache.halfsiphash_k0;	\
	uint32_t vv3 = 0x74656462 ^ cache.halfsiphash_k1;

#include "shaga/internal_halfsiphash.h"

#undef HALFSIPHASH_BEGIN_KEYS
#undef HALFSIPHASH_PARAMS
#undef HALFSIPHASH_DATA_SIZE
#undef HALFSIPHASH_DATA

	using HASH_FUNC = void (*)(const std::string_view, ReDataConfig::DigestCache &, std::string &);

	HEDLEY_WARN_UNUSED_RESULT static inline HASH_FUNC _get_digest_calc_function (const ReDataConfig::DIGEST digest)
	{
		switch (digest) {
			case ReDataConfig::DIGEST::NONE: break;

			case ReDataConfig::DIGEST::CRC8: return _calc_crc8;
			case ReDataConfig::DIGEST::CRC32: return _calc_crc32;
			case ReDataConfig::DIGEST::CRC64: return _calc_crc64;

			case ReDataConfig::DIGEST::SHA256: return _calc_sha256;
			case ReDataConfig::DIGEST::SHA512: return _calc_sha512;

			case ReDataConfig::DIGEST::HMAC_SHA256: return _calc_sha256;
			case ReDataConfig::DIGEST::HMAC_SHA512: return _calc_sha512;

			case ReDataConfig::DIGEST::HALFSIPHASH24_32: return _calc_halfsiphash24_32sv;
			case ReDataConfig::DIGEST::HALFSIPHASH24_64: return _calc_halfsiphash24_64sv;
			case ReDataConfig::DIGEST::HALFSIPHASH48_32: return _calc_halfsiphash48_32sv;
			case ReDataConfig::DIGEST::HALFSIPHASH48_64: return _calc_halfsiphash48_64sv;

			case ReDataConfig::DIGEST::SIPHASH24_64: return _calc_siphash24_64sv;
			case ReDataConfig::DIGEST::SIPHASH24_128: return _calc_siphash24_128sv;
			case ReDataConfig::DIGEST::SIPHASH48_64: return _calc_siphash48_64sv;
			case ReDataConfig::DIGEST::SIPHASH48_128: return _calc_siphash48_128sv;

			case ReDataConfig::DIGEST::_MAX: break;
		}

		cThrow ("Unsupported digest"sv);
	}

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Private class methods  //////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Public class methods  ///////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	ReDataConfig::DigestCache::DigestCache ()
	{ }

	void ReDataConfig::DigestCache::reset (void)
	{
		digest = DIGEST::CRC32;
		key.clear ();
		ipad.clear ();
		opad.clear ();
		siphash_k0 = 0;
		siphash_k1 = 0;
		halfsiphash_k0 = 0;
		halfsiphash_k1 = 0;
	}

	void ReDataConfig::calc_digest (const std::string_view plain, std::string &out, const std::string_view key) const
	{
		if (DIGEST::NONE == _used_digest) {
			out.resize (0);
			return;
		}

		const HASH_FUNC hfunc = _get_digest_calc_function (_used_digest);
		const DIGEST_HMAC_TYPE hmac_type = _get_digest_hmac_type (_used_digest);

		if (DIGEST_HMAC_TYPE::NONE == hmac_type) {
			hfunc (plain, _cache_digest, out);
			return;
		}

		if (key.empty () == true) {
			cThrow ("Key for HMAC is not provided"sv);
		}

		const size_t keysize = _get_digest_hmac_key_size (_used_digest);

		if (DIGEST_HMAC_TYPE::TYPICAL == hmac_type) {
#ifdef SHAGA_FULL
			if (_cache_digest.digest != _used_digest || _cache_digest.key != key) {
				/* Prepare a complete replacement before changing the live cache. */
				std::string new_key (key);
				std::string new_opad (keysize, 0x5c);
				std::string new_ipad (keysize, 0x36);
				std::string normalized_key;

				if (key.size () > keysize) {
					hfunc (key, _cache_digest, normalized_key);
				}
				else {
					normalized_key.assign (key);
				}
				normalized_key.resize (keysize, 0x00);

				BIN::XOR (new_ipad, normalized_key);
				BIN::XOR (new_opad, normalized_key);

				_cache_digest.key.swap (new_key);
				_cache_digest.ipad.swap (new_ipad);
				_cache_digest.opad.swap (new_opad);
				_cache_digest.digest = _used_digest;
			}

			/* Calculate H(OPAD || H(IPAD || TEXT)) without a plaintext-sized heap copy. */
			std::array<unsigned char, 64> inner {};
			std::array<unsigned char, 64> result {};
			int ret {0};
			if (DIGEST::HMAC_SHA256 == _used_digest) {
				mbedtls_sha256_context ctx;
				::mbedtls_sha256_init (&ctx);
				ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256_starts) (&ctx, 0);
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256_update) (&ctx, reinterpret_cast<const unsigned char *> (_cache_digest.ipad.data ()), _cache_digest.ipad.size ());
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256_update) (&ctx, reinterpret_cast<const unsigned char *> (plain.data ()), plain.size ());
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256_finish) (&ctx, inner.data ());
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256_starts) (&ctx, 0);
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256_update) (&ctx, reinterpret_cast<const unsigned char *> (_cache_digest.opad.data ()), _cache_digest.opad.size ());
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256_update) (&ctx, inner.data (), 32);
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha256_finish) (&ctx, result.data ());
				}
				::mbedtls_sha256_free (&ctx);
			}
			else {
				mbedtls_sha512_context ctx;
				::mbedtls_sha512_init (&ctx);
				ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512_starts) (&ctx, 0);
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512_update) (&ctx, reinterpret_cast<const unsigned char *> (_cache_digest.ipad.data ()), _cache_digest.ipad.size ());
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512_update) (&ctx, reinterpret_cast<const unsigned char *> (plain.data ()), plain.size ());
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512_finish) (&ctx, inner.data ());
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512_starts) (&ctx, 0);
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512_update) (&ctx, reinterpret_cast<const unsigned char *> (_cache_digest.opad.data ()), _cache_digest.opad.size ());
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512_update) (&ctx, inner.data (), 64);
				}
				if (0 == ret) {
					ret = ::SHAGA_MBEDTLS_SHA(mbedtls_sha512_finish) (&ctx, result.data ());
				}
				::mbedtls_sha512_free (&ctx);
			}
			if (0 != ret) {
				cThrow ("HMAC calculation failed"sv);
			}
			out.assign (reinterpret_cast<const char *> (result.data ()), _get_digest_result_size (_used_digest));
			return;
#else
		cThrow ("Digest is not supported in lite version"sv);
#endif // SHAGA_FULL
		}
		else if (DIGEST_HMAC_TYPE::SIPHASH == hmac_type) {
			if (key.size () != keysize) {
				cThrow ("Wrong digest key size. Expected {} bytes, got {} bytes."sv, keysize, key.size ());
			}

			if (_cache_digest.digest != _used_digest || _cache_digest.key != key) {
				std::string new_key (key);
				uint64_t new_k0;
				uint64_t new_k1;
				BIN::_to_uint64 (new_k0, key.data ());
				BIN::_to_uint64 (new_k1, key.data () + sizeof (uint64_t));
				_cache_digest.key.swap (new_key);
				_cache_digest.siphash_k0 = new_k0;
				_cache_digest.siphash_k1 = new_k1;
				_cache_digest.digest = _used_digest;
			}

			hfunc (plain, _cache_digest, out);
			return;
		}
		else if (DIGEST_HMAC_TYPE::HALFSIPHASH == hmac_type) {
			if (key.size () != keysize) {
				cThrow ("Wrong digest key size. Expected {} bytes, got {} bytes."sv, keysize, key.size ());
			}

			if (_cache_digest.digest != _used_digest || _cache_digest.key != key) {
				std::string new_key (key);
				uint32_t new_k0;
				uint32_t new_k1;
				BIN::_to_uint32 (new_k0, key.data ());
				BIN::_to_uint32 (new_k1, key.data () + sizeof (uint32_t));
				_cache_digest.key.swap (new_key);
				_cache_digest.halfsiphash_k0 = new_k0;
				_cache_digest.halfsiphash_k1 = new_k1;
				_cache_digest.digest = _used_digest;
			}

			hfunc (plain, _cache_digest, out);
			return;
		}
		else if (DIGEST_HMAC_TYPE::RAWKEY == hmac_type) {
			if (key.size () != keysize) {
				cThrow ("Wrong digest key size. Expected {} bytes, got {} bytes."sv, keysize, key.size ());
			}

			if (_cache_digest.digest != _used_digest || _cache_digest.key != key) {
				std::string new_key (key);
				_cache_digest.key.swap (new_key);
				_cache_digest.digest = _used_digest;
			}

			hfunc (plain, _cache_digest, out);
			return;
		}

		cThrow ("Unsupported HMAC type"sv);
	}

	HEDLEY_WARN_UNUSED_RESULT size_t ReDataConfig::get_digest_result_size (void) const
	{
		return _get_digest_result_size (_used_digest);
	}

	HEDLEY_WARN_UNUSED_RESULT size_t ReDataConfig::get_digest_hmac_key_size (void) const
	{
		return _get_digest_hmac_key_size (_used_digest);
	}

	HEDLEY_WARN_UNUSED_RESULT bool ReDataConfig::has_hmac (void) const
	{
		return _get_digest_hmac_type (_used_digest) != DIGEST_HMAC_TYPE::NONE;
	}

	HEDLEY_WARN_UNUSED_RESULT bool ReDataConfig::has_digest_result_size_at_least_bits (const size_t limit) const
	{
		return (_get_digest_result_size (_used_digest) * 8) >= limit;
	}

	HEDLEY_WARN_UNUSED_RESULT bool ReDataConfig::has_digest_hmac_key_size_at_least_bits (const size_t limit) const
	{
		return (_get_digest_hmac_key_size (_used_digest) * 8) >= limit;
	}

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Global functions  ///////////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
}
