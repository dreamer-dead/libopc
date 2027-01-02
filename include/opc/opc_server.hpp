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

#ifndef OPC_SERVER_HPP
#define OPC_SERVER_HPP

#include <memory>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <atlbase.h>

#include <opc/idl/opcda.h>

namespace opc
{
	class group;

	class da_server
	{
	public:
		struct status
		{
			FILETIME start_time{};
			FILETIME current_time{};
			FILETIME last_update_time{};
			OPCSERVERSTATE server_state = OPC_STATUS_FAILED;
			DWORD group_count = 0;
			DWORD bandwidth = 0;
			WORD major_version = 0;
			WORD minor_version = 0;
			WORD build_number = 0;
			WCHAR vendor_info[128]{};
		};

		da_server() = delete;
		explicit da_server(ATL::CComPtr<IOPCServer> srv);
		~da_server() = default;

		da_server(const da_server&) = delete;
		da_server& operator=(const da_server&) = delete;

		da_server(da_server&&) noexcept = default;
		da_server& operator=(da_server&&) noexcept = default;

		IOPCServer* get_server() const { return opc_server_; }

		void get_status(status& stat) const;

		std::unique_ptr<group> add_group(LPCWSTR group_name, bool active, DWORD update_ms, FLOAT dead_band);

	private:
		ATL::CComPtr<IOPCServer> opc_server_;
	};
} // namespace opc

#endif // OPC_SERVER_HPP
