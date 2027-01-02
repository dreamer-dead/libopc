/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <opc/opc_client.hpp>

namespace
{
	class ComEnvironment : public ::testing::Environment
	{
	public:
		void SetUp() override { ASSERT_NO_THROW(opc::initialize()); }

		void TearDown() override { opc::shutdown(); }
	};
} // namespace

int main(int argc, char** argv)
{
	::testing::InitGoogleTest(&argc, argv);
	::testing::AddGlobalTestEnvironment(new ComEnvironment());
	return RUN_ALL_TESTS();
}
