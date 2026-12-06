/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2026, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include "shaga/common.h"

#ifdef SHAGA_FULL

#include "DiSigMbedTLS.h"

namespace shaga {
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Static functions  ///////////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/* This is a random generator suitable for mbedtls functions using mt19937 from C++ std library */
	static int _random_for_mbedtls (void *p_rng, unsigned char *output, size_t output_len)
	{
		if (nullptr == p_rng) {
			cThrow ("DiSig error: Null pointer in random"sv);
		}
		randutils::mt19937_r_rng *const _rng = reinterpret_cast<randutils::mt19937_r_rng *> (p_rng);
		_rng->generate_n<uint8_t> (output, output_len);
		return 0;
	}

	static int _parse_private_key (mbedtls_pk_context *const ctx, const char *const key, const size_t key_len,
		const std::string_view pass, [[maybe_unused]] randutils::mt19937_r_rng &rng)
	{
		const auto *const key_data {reinterpret_cast<const unsigned char *> (key)};
		const auto *const pass_data {reinterpret_cast<const unsigned char *> (pass.data ())};
		#if MBEDTLS_VERSION_MAJOR >= 3
		return ::mbedtls_pk_parse_key (ctx, key_data, key_len, pass_data, pass.size (), _random_for_mbedtls, &rng);
		#else
		return ::mbedtls_pk_parse_key (ctx, key_data, key_len, pass_data, pass.size ());
		#endif
	}

	static int _parse_private_key_file (mbedtls_pk_context *const ctx, const char *const fname, const char *const pass,
		[[maybe_unused]] randutils::mt19937_r_rng &rng)
	{
		#if MBEDTLS_VERSION_MAJOR >= 3
		return ::mbedtls_pk_parse_keyfile (ctx, fname, pass, _random_for_mbedtls, &rng);
		#else
		return ::mbedtls_pk_parse_keyfile (ctx, fname, pass);
		#endif
	}

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Private class methods  //////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//  Public class methods  ///////////////////////////////////////////////////////////////////////////////////////
	/////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	DiSigPrivate::DiSigPrivate ()
	{
		::mbedtls_pk_init (&_enc_ctx);
	}

	DiSigPrivate::~DiSigPrivate ()
	{
		::mbedtls_pk_free (&_enc_ctx);
	}

	void DiSigPrivate::generate_new_keypair (const std::string_view curve_type)
	{
		int ret;

		::mbedtls_pk_free (&_enc_ctx);
		::mbedtls_pk_init (&_enc_ctx);

		try {
			const mbedtls_ecp_curve_info *curve_info = ::mbedtls_ecp_curve_info_from_name (s_c_str (curve_type));
			if (nullptr == curve_info) {
				cThrow ("Unknown curve '{}'"sv, curve_type);
			}

			ret = ::mbedtls_pk_setup (&_enc_ctx, ::mbedtls_pk_info_from_type (MBEDTLS_PK_ECKEY));
			check_error (ret);

			ret = ::mbedtls_ecp_gen_key (curve_info->grp_id, ::mbedtls_pk_ec (_enc_ctx), _random_for_mbedtls, &_rng);
			check_error (ret);
		}
		catch (...) {
			::mbedtls_pk_free (&_enc_ctx);
			::mbedtls_pk_init (&_enc_ctx);
			throw;
		}
	}

	SHAGA_STRV std::string_view DiSigPrivate::get_curve_type (void) const
	{
		return get_name (_enc_ctx);
	}

	void DiSigPrivate::set_private_key_pem (const std::string_view key, const std::string_view pass)
	{
		::mbedtls_pk_free (&_enc_ctx);
		::mbedtls_pk_init (&_enc_ctx);

		const int ret {_parse_private_key (&_enc_ctx, s_c_str (key), key.size () + 1, pass, _rng)};
		check_error (ret);

		can_do (_enc_ctx);
	}

	void DiSigPrivate::set_private_key_pem (const std::string_view key)
	{
		::mbedtls_pk_free (&_enc_ctx);
		::mbedtls_pk_init (&_enc_ctx);

		const int ret {_parse_private_key (&_enc_ctx, s_c_str (key), key.size () + 1, {}, _rng)};
		check_error (ret);

		can_do (_enc_ctx);
	}

	void DiSigPrivate::set_private_key_der (const std::string_view key, const std::string_view pass)
	{
		::mbedtls_pk_free (&_enc_ctx);
		::mbedtls_pk_init (&_enc_ctx);

		const int ret {_parse_private_key (&_enc_ctx, key.data (), key.size (), pass, _rng)};
		check_error (ret);

		can_do (_enc_ctx);
	}

	void DiSigPrivate::set_private_key_der (const std::string_view key)
	{
		::mbedtls_pk_free (&_enc_ctx);
		::mbedtls_pk_init (&_enc_ctx);

		const int ret {_parse_private_key (&_enc_ctx, key.data (), key.size (), {}, _rng)};
		check_error (ret);

		can_do (_enc_ctx);
	}

	void DiSigPrivate::load_private_key (const std::string_view fname, const std::string_view pass)
	{
		::mbedtls_pk_free (&_enc_ctx);
		::mbedtls_pk_init (&_enc_ctx);

		const int ret {_parse_private_key_file (&_enc_ctx, s_c_str (fname), s_c_str (pass), _rng)};
		check_error (ret);

		can_do (_enc_ctx);
	}

	void DiSigPrivate::load_private_key (const std::string_view fname)
	{
		::mbedtls_pk_free (&_enc_ctx);
		::mbedtls_pk_init (&_enc_ctx);

		const int ret {_parse_private_key_file (&_enc_ctx, s_c_str (fname), nullptr, _rng)};
		check_error (ret);

		can_do (_enc_ctx);
	}

	void DiSigPrivate::save_keypair_pem (const std::string_view fname_priv, const std::string_view fname_pub)
	{
		int ret;

		::memset (_output_buf, 0, sizeof (_output_buf));
		ret = ::mbedtls_pk_write_key_pem (&_enc_ctx, _output_buf, sizeof (_output_buf) - 1);
		check_error (ret);
		dump_to_file (fname_priv, _output_buf);

		::memset (_output_buf, 0, sizeof (_output_buf));
		ret = ::mbedtls_pk_write_pubkey_pem (&_enc_ctx, _output_buf, sizeof (_output_buf) - 1);
		check_error (ret);
		dump_to_file (fname_pub, _output_buf);
	}

	void DiSigPrivate::save_keypair_der (const std::string_view fname_priv, const std::string_view fname_pub)
	{
		int ret;

		::memset (_output_buf, 0, sizeof (_output_buf));
		ret = ::mbedtls_pk_write_key_der (&_enc_ctx, _output_buf, sizeof (_output_buf));
		check_error (ret, true);
		dump_to_file (fname_priv, _output_buf + sizeof (_output_buf) - ret, ret);

		::memset (_output_buf, 0, sizeof (_output_buf));
		ret = ::mbedtls_pk_write_pubkey_der (&_enc_ctx, _output_buf, sizeof (_output_buf));
		check_error (ret, true);
		dump_to_file (fname_pub, _output_buf + sizeof (_output_buf) - ret, ret);
	}

	void DiSigPrivate::save_keypair_raw (const std::string_view fname_priv, const std::string_view fname_pub)
	{
		{
			const std::string buf = get_private_key_raw ();
			dump_to_file (fname_priv, buf);
		}
		{
			const std::string buf = get_public_key_raw ();
			dump_to_file (fname_pub, buf);
		}
	}

	std::string DiSigPrivate::get_private_key_pem (void)
	{
		::memset (_output_buf, 0, sizeof (_output_buf));
		const int ret = ::mbedtls_pk_write_key_pem (&_enc_ctx, _output_buf, sizeof (_output_buf) - 1);
		check_error (ret);

		return std::string (reinterpret_cast<const char *> (_output_buf));
	}

	std::string DiSigPrivate::get_private_key_der (void)
	{
		const int ret = ::mbedtls_pk_write_key_der (&_enc_ctx, _output_buf, sizeof (_output_buf));
		check_error (ret, true);

		return std::string (reinterpret_cast<const char *> (_output_buf) + sizeof (_output_buf) - ret, ret);
	}

	std::string DiSigPrivate::get_private_key_raw (void)
	{
		if (MBEDTLS_PK_ECKEY != ::mbedtls_pk_get_type (&_enc_ctx)) {
			cThrow ("DiSig error: Raw export is only supported for EC keys"sv);
		}
		const mbedtls_ecp_keypair *const ec = ::mbedtls_pk_ec (_enc_ctx);

		#if MBEDTLS_VERSION_MAJOR >= 3
		DiSigMbedTLSGroup group {};
		DiSigMbedTLSInteger key {};
		check_error (::mbedtls_ecp_export (ec, &group.value, &key.value, nullptr));
		const size_t expected_len {::mbedtls_mpi_size (&group.value.P)};
		const mbedtls_mpi *const d {&key.value};
		#else
		const size_t expected_len {::mbedtls_mpi_size (&ec->grp.P)};
		const mbedtls_mpi *const d {&ec->d};
		#endif
		const size_t len {::mbedtls_mpi_size (d)};

		if (expected_len != len) {
			cThrow ("DiSig error: Output size does not match expected length"sv);
		}

		check_error (::mbedtls_mpi_write_binary (d, _output_buf, len));
		return std::string (reinterpret_cast<const char *> (_output_buf), len);
	}

	std::string DiSigPrivate::get_public_key_pem (void)
	{
		::memset (_output_buf, 0, sizeof (_output_buf));
		const int ret = ::mbedtls_pk_write_pubkey_pem (&_enc_ctx, _output_buf, sizeof (_output_buf) - 1);
		check_error (ret);

		return std::string (reinterpret_cast<const char *> (_output_buf));
	}

	std::string DiSigPrivate::get_public_key_der (void)
	{
		const int ret = ::mbedtls_pk_write_pubkey_der (&_enc_ctx, _output_buf, sizeof (_output_buf));
		check_error (ret, true);

		return std::string (reinterpret_cast<const char *> (_output_buf) + sizeof (_output_buf) - ret, ret);
	}

	std::string DiSigPrivate::get_public_key_raw (void)
	{
		if (MBEDTLS_PK_ECKEY != ::mbedtls_pk_get_type (&_enc_ctx)) {
			cThrow ("DiSig error: Raw export is only supported for EC keys"sv);
		}
		const mbedtls_ecp_keypair *const ec = ::mbedtls_pk_ec (_enc_ctx);

		#if MBEDTLS_VERSION_MAJOR >= 3
		const mbedtls_ecp_curve_info *const curve {::mbedtls_ecp_curve_info_from_grp_id (::mbedtls_ecp_keypair_get_group_id (ec))};
		if (nullptr == curve) {
			cThrow ("DiSig error: Unknown curve"sv);
		}
		const size_t width {(static_cast<size_t> (curve->bit_size) + 7) / 8};
		size_t len {0};
		check_error (::mbedtls_ecp_write_public_key (ec, MBEDTLS_ECP_PF_UNCOMPRESSED, &len, _output_buf, sizeof (_output_buf)));
		/* The raw format omits the point tag and requires both coordinates to occupy the full width. */
		if (((2 * width + 1) != len) || (0x04 != _output_buf[0]) || (0 == _output_buf[1]) || (0 == _output_buf[1 + width])) {
			cThrow ("DiSig error: Output size does not match expected length"sv);
		}
		return std::string (reinterpret_cast<const char *> (_output_buf + 1), len - 1);
		#else
		const size_t expected_len = ::mbedtls_mpi_size (&ec->grp.P);

		std::string output;
		output.reserve (expected_len * 2);

		auto func = [&](const mbedtls_mpi *P) -> void {
			const size_t len = ::mbedtls_mpi_size (P);
			const int ret = ::mbedtls_mpi_write_binary (P, _output_buf, sizeof (_output_buf));
			check_error (ret);
			output.append (reinterpret_cast<const char *> (_output_buf) + sizeof (_output_buf) - len, len);
		};

		func (&ec->Q.X);
		func (&ec->Q.Y);

		if (output.size () != (expected_len * 2)) {
			cThrow ("DiSig error: Output size does not match expected length"sv);
		}

		return output;
		#endif
	}

	std::string DiSigPrivate::sign (const mbedtls_md_type_t md_alg, const std::string_view hsh)
	{
		check_hash (md_alg, hsh);

		#if MBEDTLS_VERSION_MAJOR >= 3
		unsigned char sgn[MBEDTLS_PK_SIGNATURE_MAX_SIZE];
		#else
		unsigned char sgn[MBEDTLS_MPI_MAX_SIZE];
		#endif
		size_t sgn_len {0};
		const int ret {::mbedtls_pk_sign (&_enc_ctx, md_alg, reinterpret_cast<const unsigned char *> (hsh.data ()), hsh.size (), sgn,
			#if MBEDTLS_VERSION_MAJOR >= 3
				sizeof (sgn),
			#endif
			&sgn_len, _random_for_mbedtls, &_rng)};
		check_error (ret);

		return std::string (reinterpret_cast<const char *> (sgn), sgn_len);
	}

	std::string DiSigPrivate::sign_raw (const mbedtls_md_type_t md_alg, const std::string_view hsh)
	{
		if (MBEDTLS_PK_ECKEY != ::mbedtls_pk_get_type (&_enc_ctx)) {
			cThrow ("DiSig error: Raw export is only supported for EC keys"sv);
		}
		mbedtls_ecp_keypair *const ec {::mbedtls_pk_ec (_enc_ctx)};
		#if MBEDTLS_VERSION_MAJOR >= 3
		DiSigMbedTLSGroup group {};
		DiSigMbedTLSInteger key {};
		check_error (::mbedtls_ecp_export (ec, &group.value, &key.value, nullptr));
		mbedtls_ecp_group *const grp {&group.value};
		const mbedtls_mpi *const d {&key.value};
		#else
		mbedtls_ecp_group *const grp {&ec->grp};
		const mbedtls_mpi *const d {&ec->d};
		#endif

		mbedtls_mpi r;
		mbedtls_mpi s;

		::mbedtls_mpi_init (&r);
		::mbedtls_mpi_init (&s);

		try {
			{
				#if MBEDTLS_VERSION_MAJOR >= 3
				const int ret {::mbedtls_ecdsa_sign_det_ext (grp, &r, &s, d, reinterpret_cast<const unsigned char *> (hsh.data ()), hsh.size (), md_alg, _random_for_mbedtls, &_rng)};
				#else
				const int ret {::mbedtls_ecdsa_sign_det (grp, &r, &s, d, reinterpret_cast<const unsigned char *> (hsh.data ()), hsh.size (), md_alg)};
				#endif
				check_error (ret);
			}

			const size_t expected_len = ::mbedtls_mpi_size (&grp->P);

			std::string output;
			output.reserve (expected_len * 2);

			auto func = [&](const mbedtls_mpi *P) -> void {
				const size_t len = ::mbedtls_mpi_size (P);
				const int ret = ::mbedtls_mpi_write_binary (P, _output_buf, sizeof (_output_buf));
				check_error (ret);
				output.append (reinterpret_cast<const char *> (_output_buf) + sizeof (_output_buf) - len, len);
			};

			func (&r);
			func (&s);

			if (output.size () != (expected_len * 2)) {
				cThrow ("DiSig error: Output size does not match expected length"sv);
			}

			::mbedtls_mpi_free (&r);
			::mbedtls_mpi_free (&s);

			return output;
		}
		catch (...) {
			::mbedtls_mpi_free (&r);
			::mbedtls_mpi_free (&s);

			throw;
		}
	}
}

#endif // SHAGA_FULL
