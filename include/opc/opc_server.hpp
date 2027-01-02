/*
 *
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
			FILETIME ftStartTime{};
			FILETIME ftCurrentTime{};
			FILETIME ftLastUpdateTime{};
			OPCSERVERSTATE dwServerState = OPC_STATUS_FAILED;
			DWORD dwGroupCount = 0;
			DWORD dwBandWidth = 0;
			WORD wMajorVersion = 0;
			WORD wMinorVersion = 0;
			WORD wBuildNumber = 0;
			WCHAR vendorInfo[128]{};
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
