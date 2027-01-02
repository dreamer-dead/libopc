/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <algorithm>
#include <memory>
#include <string>

#include <opc/opc_host.hpp>
#include "opc_remote_host.hpp"
#include "opc_local_host.hpp"

namespace opc
{
	std::unique_ptr<host> make_host(LPCOLESTR address)
	{
		std::basic_string<OLECHAR> addr(address);
		std::transform(addr.begin(), addr.end(), addr.begin(), &::tolower);
		if (addr == OLESTR("localhost") || addr == OLESTR("127.0.0.1"))
		{
			// localhost
			return make_local_host();
		}

		// remote host
		return std::make_unique<remote_host>(address);
	}

	std::unique_ptr<host> make_local_host()
	{
		return std::make_unique<local_host>();
	}
} // namespace opc
