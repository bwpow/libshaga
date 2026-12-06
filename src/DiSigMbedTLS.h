#pragma once

#if MBEDTLS_VERSION_MAJOR >= 3
namespace shaga {
	template <typename T, void (*Init)(T *), void (*Free)(T *)>
	class DiSigMbedTLSValue {
		public:
			T value {};

			DiSigMbedTLSValue () { Init (&value); }
			~DiSigMbedTLSValue () { Free (&value); }
			DiSigMbedTLSValue (const DiSigMbedTLSValue &) = delete;
			DiSigMbedTLSValue& operator= (const DiSigMbedTLSValue &) = delete;
	};

	using DiSigMbedTLSGroup = DiSigMbedTLSValue<mbedtls_ecp_group, ::mbedtls_ecp_group_init, ::mbedtls_ecp_group_free>;
	using DiSigMbedTLSPoint = DiSigMbedTLSValue<mbedtls_ecp_point, ::mbedtls_ecp_point_init, ::mbedtls_ecp_point_free>;
	using DiSigMbedTLSInteger = DiSigMbedTLSValue<mbedtls_mpi, ::mbedtls_mpi_init, ::mbedtls_mpi_free>;
}
#endif
