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
		cotask_holder<OPCSERVERSTATUS> serverStatus;
		HRESULT result = opc_server_->GetStatus(serverStatus.addr());
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed to get status"));
		}

		stat.ftStartTime = serverStatus->ftStartTime;
		stat.ftCurrentTime = serverStatus->ftCurrentTime;
		stat.ftLastUpdateTime = serverStatus->ftLastUpdateTime;
		stat.dwServerState = serverStatus->dwServerState;
		stat.dwGroupCount = serverStatus->dwGroupCount;
		stat.dwBandWidth = serverStatus->dwBandWidth;
		stat.wMajorVersion = serverStatus->wMajorVersion;
		stat.wMinorVersion = serverStatus->wMinorVersion;
		stat.wBuildNumber = serverStatus->wBuildNumber;
		if (serverStatus->szVendorInfo)
		{
			lstrcpynW(stat.vendorInfo, serverStatus->szVendorInfo,
			          sizeof(stat.vendorInfo) / sizeof(stat.vendorInfo[0]));
			::CoTaskMemFree(serverStatus->szVendorInfo);
		}
		else
		{
			stat.vendorInfo[0] = L'\0';
		}
	}

	std::unique_ptr<group> da_server::add_group(LPCWSTR group_name, bool active, DWORD update_ms, FLOAT dead_band)
	{
		DWPRINT(L"da_server::add_group( %s, %s, %u, %f )\n", group_name, (active ? L"active" : L"inactive"), update_ms,
		        dead_band);

		return std::make_unique<group>(group_name, active, update_ms, dead_band, opc_server_);
	}
} // namespace opc
