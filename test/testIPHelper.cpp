/******************************************************************************
Shaga library is released under the New BSD license (see LICENSE.md):

Copyright (c) 2012-2025, SAGE team s.r.o., Samuel Kupka

All rights reserved.
*******************************************************************************/
#include <gtest/gtest.h>

using namespace shaga;

static_assert (noexcept (std::declval<const IPHelper &> ().get_af ()));
static_assert (noexcept (std::declval<const IPHelper &> ().get_sockaddr_storage ()));

TEST (IPHelperTest, IPv4Basic)
{
	// Create IPv4 object with mask, check IP, subnet and broadcast strings.
	IPHelper ip (IPHelper::Type::IPv4, "ipv4:192.168.1.10/24");
	EXPECT_EQ (ip.get_ip_string (false), "192.168.1.10");
	EXPECT_EQ (ip.get_subnet_string (false), "192.168.1.0");
	EXPECT_EQ (ip.get_broadcast_string (false), "192.168.1.255");
	EXPECT_TRUE (ip.is_host ());
	EXPECT_FALSE (ip.is_subnet ());
	EXPECT_FALSE (ip.is_broadcast ());
}

TEST (IPHelperTest, IPv4Host)
{
	// Without mask provided, should default to /32 - acting as host.
	IPHelper ip (IPHelper::Type::IPv4, "ipv4:127.0.0.1");
	EXPECT_EQ (ip.get_ip_string (false), "127.0.0.1");
	EXPECT_TRUE (ip.is_host ());
	EXPECT_FALSE (ip.is_subnet ());
	EXPECT_FALSE (ip.is_broadcast ());
}

TEST (IPHelperTest, IPv6Basic)
{
	// Create IPv6 object with explicit mask /128.
	IPHelper ip (IPHelper::Type::IPv6, "ipv6:[::1]/128");
	EXPECT_EQ (ip.get_ip_string (false), "::1");
	EXPECT_TRUE (ip.is_host ());

	// Set port and check.
	ip.set_port (8080);
	EXPECT_EQ (ip.get_port (), 8080);
}

TEST (IPHelperTest, SubnetEqualityAndOperators)
{
	// Two IPv4 addresses in the same subnet.
	IPHelper ip1 (IPHelper::Type::IPv4, "ipv4:192.168.1.10/24");
	IPHelper ip2 (IPHelper::Type::IPv4, "ipv4:192.168.1.20/24");
	EXPECT_TRUE (ip1.is_in_my_subnet (ip2));
	EXPECT_TRUE (ip2.is_in_my_subnet (ip1));
	EXPECT_TRUE (ip1 || ip2);

	// Comparison operators.
	EXPECT_FALSE (ip1 == ip2);	// different host bits
	EXPECT_TRUE (ip1 < ip2 || ip2 < ip1);
}

TEST (IPHelperTest, ConversionFunctions)
{
	// Test convert_to_subnet and convert_to_broadcast.
	IPHelper ip (IPHelper::Type::IPv4, "ipv4:192.168.1.130/24");
	ip.convert_to_subnet ();
	EXPECT_EQ (ip.get_ip_string (false), "192.168.1.0");

	// recreate and test broadcast conversion.
	IPHelper ip2 (IPHelper::Type::IPv4, "ipv4:192.168.1.130/24");
	ip2.convert_to_broadcast ();
	EXPECT_EQ (ip2.get_ip_string (false), "192.168.1.255");
}

TEST (IPHelperTest, InvalidInput)
{
	// Expect an exception when given invalid IP string.
	EXPECT_THROW ({ IPHelper ip (IPHelper::Type::IPv4, "invalid:input/24"); }, std::exception);

	IPHelper ip (IPHelper::Type::IPv4, "ipv4:192.168.1.10/24");
	EXPECT_NO_THROW (ip.set_mask (16));
	EXPECT_EQ (16, ip.get_mask ());
	EXPECT_THROW (ip.set_mask (33), std::exception);
	EXPECT_THROW ((IPHelper {IPHelper::Type::IPv4, "ipv4:192.168.1.10/"}), CommonException);
	EXPECT_THROW ((IPHelper {IPHelper::Type::IPv6, "ipv6:[::1]/+"}), CommonException);
	EXPECT_NO_THROW ((IPHelper {IPHelper::Type::IPv4, "ipv4:192.168.1.10/0"}));
}

TEST (IPHelperTest, MasksAndSockaddrMetadata)
{
	IPHelper ip6 (IPHelper::Type::IPv6, "ipv6:[2001:db8:abcd:12ff::1]:4321/56");
	EXPECT_EQ ("ffff:ffff:ffff:ff00::", ip6.get_mask_string ());
	ip6.convert_to_subnet ();
	const struct sockaddr_storage subnet6 = ip6.get_sockaddr_storage ();
	const struct sockaddr_in6 *const addr6 = reinterpret_cast<const struct sockaddr_in6 *>(&subnet6);
	EXPECT_EQ (AF_INET6, addr6->sin6_family);
	EXPECT_EQ (4321, ntohs (addr6->sin6_port));

	IPHelper ip4 (IPHelper::Type::IPv4, "ipv4:[192.168.1.10]:1234/0");
	EXPECT_EQ ("0.0.0.0", ip4.get_mask_string ());
	ip4.convert_to_broadcast ();
	const struct sockaddr_storage broadcast4 = ip4.get_sockaddr_storage ();
	const struct sockaddr_in *const addr4 = reinterpret_cast<const struct sockaddr_in *>(&broadcast4);
	EXPECT_EQ (AF_INET, addr4->sin_family);
	EXPECT_EQ (1234, ntohs (addr4->sin_port));
	EXPECT_EQ ("255.255.255.255", ip4.get_ip_string (false));
}

TEST (IPHelperTest, EveryMaskLengthProducesNetworkOrderBits)
{
	IPHelper ip4 (IPHelper::Type::IPv4, "ipv4:192.0.2.1");
	for (int mask {0}; (mask <= 32); ++mask) {
		ip4.set_mask (mask);
		const struct sockaddr_storage storage {ip4.get_mask_struct ()};
		const struct sockaddr_in *const addr {reinterpret_cast<const struct sockaddr_in *>(&storage)};
		ASSERT_EQ (AF_INET, addr->sin_family);
		for (size_t index {0}; (index < sizeof (addr->sin_addr)); ++index) {
			const int remaining {mask - static_cast<int> (index * 8)};
			const uint8_t expected {static_cast<uint8_t> ((8 <= remaining) ? UINT8_MAX : ((0 >= remaining) ? 0 : (UINT8_MAX << (8 - remaining))))};
			EXPECT_EQ (expected, reinterpret_cast<const uint8_t *>(&addr->sin_addr)[index]) << "mask=" << mask << " byte=" << index;
		}
	}

	IPHelper ip6 (IPHelper::Type::IPv6, "ipv6:[2001:db8::1]");
	for (int mask {0}; (mask <= 128); ++mask) {
		ip6.set_mask (mask);
		const struct sockaddr_storage storage {ip6.get_mask_struct ()};
		const struct sockaddr_in6 *const addr {reinterpret_cast<const struct sockaddr_in6 *>(&storage)};
		ASSERT_EQ (AF_INET6, addr->sin6_family);
		for (size_t index {0}; (index < sizeof (addr->sin6_addr)); ++index) {
			const int remaining {mask - static_cast<int> (index * 8)};
			const uint8_t expected {static_cast<uint8_t> ((8 <= remaining) ? UINT8_MAX : ((0 >= remaining) ? 0 : (UINT8_MAX << (8 - remaining))))};
			EXPECT_EQ (expected, reinterpret_cast<const uint8_t *>(&addr->sin6_addr)[index]) << "mask=" << mask << " byte=" << index;
		}
	}
}

TEST (IPHelperTest, BitwiseOperationsPreserveSocketMetadata)
{
	struct sockaddr_storage storage {};
	struct sockaddr_in6 *const source {reinterpret_cast<struct sockaddr_in6 *>(&storage)};
	source->sin6_family = AF_INET6;
	source->sin6_port = htons (3210);
	source->sin6_scope_id = 17;
	ASSERT_EQ (1, ::inet_pton (AF_INET6, "fe80::1234", &source->sin6_addr));

	IPHelper ip (storage);
	ip.set_mask (73);
	const struct sockaddr_storage subnet {ip.get_subnet_struct ()};
	const struct sockaddr_storage broadcast {ip.get_broadcast_struct ()};
	const struct sockaddr_in6 *const subnet6 {reinterpret_cast<const struct sockaddr_in6 *>(&subnet)};
	const struct sockaddr_in6 *const broadcast6 {reinterpret_cast<const struct sockaddr_in6 *>(&broadcast)};
	EXPECT_EQ (AF_INET6, subnet6->sin6_family);
	EXPECT_EQ (3210, ntohs (subnet6->sin6_port));
	EXPECT_EQ (17u, subnet6->sin6_scope_id);
	EXPECT_EQ (AF_INET6, broadcast6->sin6_family);
	EXPECT_EQ (3210, ntohs (broadcast6->sin6_port));
	EXPECT_EQ (17u, broadcast6->sin6_scope_id);

	const struct sockaddr_storage inverted {IPHelper::NOT (AF_INET6, storage)};
	const struct sockaddr_in6 *const inverted6 {reinterpret_cast<const struct sockaddr_in6 *>(&inverted)};
	EXPECT_EQ (AF_INET6, inverted6->sin6_family);
	EXPECT_EQ (3210, ntohs (inverted6->sin6_port));
	EXPECT_EQ (17u, inverted6->sin6_scope_id);
}
