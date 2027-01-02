/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <cwchar>

#include <opc/opc_exception.hpp>

namespace opc
{
	opc_exception::opc_exception(HRESULT res, LPCOLESTR message) noexcept : result_(res)
	{
		if (message != nullptr && *message != L'\0')
		{
			_snwprintf_s(message_.data(), message_.size(), _TRUNCATE, L"HRESULT = 0x%lX\n%ls",
			             static_cast<unsigned long>(res), message);
		}
		else
		{
			_snwprintf_s(message_.data(), message_.size(), _TRUNCATE, L"HRESULT = 0x%lX",
			             static_cast<unsigned long>(res));
		}
	}

	opc_exception::opc_exception(HRESULT res) noexcept : opc_exception(res, nullptr) {}

	opc_exception::opc_exception(LPCOLESTR message) noexcept : result_(E_FAIL)
	{
		if (message != nullptr)
		{
			_snwprintf_s(message_.data(), message_.size(), _TRUNCATE, L"%ls", message);
		}
	}
} // namespace opc
