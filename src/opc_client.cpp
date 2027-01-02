/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <ObjBase.h>

#include <opc/opc_client.hpp>
#include <opc/opc_exception.hpp>

namespace opc
{
	void initialize()
	{
		HRESULT result = ::CoInitializeEx(nullptr, COINIT_MULTITHREADED);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("CoInitialize failed"));
		}

		result = ::CoInitializeSecurity(nullptr, -1, nullptr, nullptr, RPC_C_AUTHN_LEVEL_NONE,
		                                RPC_C_IMP_LEVEL_IMPERSONATE, nullptr, EOAC_NONE, nullptr);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("CoInitializeSecurity failed"));
		}
	}

	void shutdown()
	{
		::CoUninitialize();
	}
} // namespace opc
