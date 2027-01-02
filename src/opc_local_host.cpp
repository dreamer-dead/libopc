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
#include "opc_local_host.hpp"
#include "opc_log.hpp"
#include "opc_memory.hpp"
#include <opc/opc_server.hpp>

namespace opc
{
	local_host::local_host()
	{
		HRESULT result = ::CoCreateInstance(CLSID_StdComponentCategoriesMgr, nullptr, CLSCTX_INPROC_SERVER,
		                                    IID_ICatInformation, (void**)&root_);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed to get IID_ICatInformation"));
		}
	}

	void local_host::get_clsid(const CATID& cat_id, LPCOLESTR server_name, CLSID& server_id)
	{
		if (server_name == nullptr || *server_name == L'\0')
		{
			throw opc_exception(E_INVALIDARG, OLESTR("Invalid server name"));
		}

		DWPRINT(L"get_clsid( %ls )\n", server_name);

		CATID impl_list[1] = {cat_id};
		ATL::CComPtr<IEnumCLSID> enum_clsid;
		HRESULT result = root_->EnumClassesOfCategories(1, impl_list, 0, nullptr, &enum_clsid);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed to get enum for categories"));
		}

		GUID glist{};
		ULONG actual = 0;
		while (enum_clsid->Next(1, &glist, &actual) == S_OK)
		{
			cotask_holder<OLECHAR> prog_id;

			HRESULT res = ProgIDFromCLSID(glist, prog_id.addr());
			if (FAILED(res))
			{
				throw opc_exception(res, OLESTR("Failed to get ProgId from ClassId"));
			}

			DWPRINT(L"progId = %ls\n", prog_id.get());
			if (lstrcmpW(prog_id.get(), server_name) == 0)
			{
				server_id = glist;

				return;
			}
		}

		throw opc_exception(REGDB_E_CLASSNOTREG, OLESTR("OPC server not found"));
	}

	std::unique_ptr<da_server> local_host::connect_to(const CLSID& clsid)
	{
		ATL::CComPtr<IClassFactory> class_factory_ptr;
		HRESULT result =
		    ::CoGetClassObject(clsid, CLSCTX_LOCAL_SERVER, nullptr, IID_IClassFactory, (void**)&class_factory_ptr);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed get Class factory"));
		}

		ATL::CComPtr<IUnknown> unknown_ptr;
		result = class_factory_ptr->CreateInstance(nullptr, IID_IUnknown, (void**)&unknown_ptr);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed get create OPC server ref"));
		}

		ATL::CComPtr<IOPCServer> server_ptr;
		result = unknown_ptr->QueryInterface(IID_IOPCServer, (void**)&server_ptr);
		if (FAILED(result))
		{
			throw opc_exception(result, OLESTR("Failed obtain IID_IOPCServer interface from server"));
		}

		return std::make_unique<opc::da_server>(std::move(server_ptr));
	}
} // namespace opc
