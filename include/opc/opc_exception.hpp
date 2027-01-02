/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#if defined _MSC_VER && (_MSC_VER >= 1000)
#pragma once
#endif

#ifndef OPC_EXCEPTION_HPP
#define OPC_EXCEPTION_HPP

#include <array>
#include <cstddef>
#include <exception>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <wtypes.h>

namespace opc
{
	class opc_exception : public std::exception
	{
	public:
		static constexpr std::size_t max_message_length = 256;

		opc_exception() = delete;
		explicit opc_exception(HRESULT res) noexcept;
		explicit opc_exception(LPCOLESTR message) noexcept;
		opc_exception(HRESULT res, LPCOLESTR message) noexcept;

		opc_exception(const opc_exception&) noexcept = default;
		opc_exception& operator=(const opc_exception&) noexcept = default;
		opc_exception(opc_exception&&) noexcept = default;
		opc_exception& operator=(opc_exception&&) noexcept = default;
		~opc_exception() noexcept override = default;

		const char* what() const noexcept override { return "opc_exception"; }
		virtual LPCOLESTR ole_what() const noexcept { return message_.data(); }
		HRESULT error_code() const noexcept { return result_; }

	private:
		std::array<OLECHAR, max_message_length> message_{};
		HRESULT result_ = E_FAIL;
	};
} // namespace opc

#endif // OPC_EXCEPTION_HPP
