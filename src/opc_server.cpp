/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <memory>
#include <utility>

#include <opc/opc_exception.hpp>
#include <opc/opc_group.hpp>
#include "opc_log.hpp"
#include "opc_memory.hpp"
#include <opc/opc_server.hpp>

namespace opc
{
	da_server::da_server(ATL::CComPtr<IOPCServer> srv) : opc_server_(std::move(srv))
	{
		if (!opc_server_)
		{
			throw opc_exception(E_INVALIDARG, OLESTR("Invalid IOPCServer pointer"));
		}
	}

	void da_server::get_status(da_server::status& stat) const
	{
		cotask_holder<OPCSERVERSTATUS> server_status;
		HRESULT result = opc_server_->GetStatus(server_status.addr());
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed to get status"));
		}

		stat.start_time = server_status->ftStartTime;
		stat.current_time = server_status->ftCurrentTime;
		stat.last_update_time = server_status->ftLastUpdateTime;
		stat.server_state = server_status->dwServerState;
		stat.group_count = server_status->dwGroupCount;
		stat.bandwidth = server_status->dwBandWidth;
		stat.major_version = server_status->wMajorVersion;
		stat.minor_version = server_status->wMinorVersion;
		stat.build_number = server_status->wBuildNumber;
		if (server_status->szVendorInfo)
		{
			lstrcpynW(stat.vendor_info, server_status->szVendorInfo,
			          sizeof(stat.vendor_info) / sizeof(stat.vendor_info[0]));
			::CoTaskMemFree(server_status->szVendorInfo);
		}
		else
		{
			stat.vendor_info[0] = L'\0';
		}
	}

	std::unique_ptr<group> da_server::add_group(LPCWSTR group_name, bool active, DWORD update_ms, FLOAT dead_band)
	{
		DWPRINT(L"da_server::add_group( %ls, %ls, %lu, %f )\n", (group_name ? group_name : L"(null)"),
		        (active ? L"active" : L"inactive"), static_cast<unsigned long>(update_ms),
		        static_cast<double>(dead_band));

		return std::make_unique<group>(group_name, active, update_ms, dead_band, opc_server_);
	}
} // namespace opc
