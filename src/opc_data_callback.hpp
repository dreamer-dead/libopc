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

#ifndef OPC_DATA_CALLBACK_HPP
#define OPC_DATA_CALLBACK_HPP

#include <atlbase.h>
#include <atlcom.h>

#include <opc/idl/opccomn.h>
#include <opc/idl/OpcEnum.h>
#include <opc/idl/opcda.h>

#include <opc/opc_group.hpp>

namespace opc
{
	class /* ATL_NO_VTABLE */ data_callback final : public CComObjectRootEx<CComMultiThreadModel>,
	                                                public IOPCDataCallback
	{
	private:
		group& owner_;

	public:
		data_callback() = delete;
		explicit data_callback(group& grp);
		~data_callback();

		data_callback(const data_callback&) = delete;
		data_callback& operator=(const data_callback&) = delete;
		data_callback(data_callback&&) = delete;
		data_callback& operator=(data_callback&&) = delete;

		// IUnknown:
		STDMETHOD(QueryInterface)(REFIID iid, LPVOID* ppInterface) override;
		STDMETHODIMP_(ULONG) AddRef() override;
		STDMETHODIMP_(ULONG) Release() override;

		// IOPCDataCallback:
		// Minimal set of callback methods to work with OPC server.
		STDMETHOD(OnDataChange)(DWORD dwTransid, OPCHANDLE hGroup, HRESULT hrMasterquality, HRESULT hrMastererror,
		                        DWORD dwCount, OPCHANDLE* phClientItems, VARIANT* pvValues, WORD* pwQualities,
		                        FILETIME* pftTimeStamps, HRESULT* pErrors) override;
		STDMETHOD(OnReadComplete)(DWORD dwTransid, OPCHANDLE hGroup, HRESULT hrMasterquality, HRESULT hrMastererror,
		                          DWORD dwCount, OPCHANDLE* phClientItems, VARIANT* pvValues, WORD* pwQualities,
		                          FILETIME* pftTimeStamps, HRESULT* pErrors) override;
		STDMETHOD(OnWriteComplete)(DWORD dwTransid, OPCHANDLE hGroup, HRESULT hrMastererr, DWORD dwCount,
		                           OPCHANDLE* pClienthandles, HRESULT* pErrors) override;
		STDMETHOD(OnCancelComplete)(DWORD dwTransid, OPCHANDLE hGroup) override;
	};
} // namespace opc

#endif // OPC_DATA_CALLBACK_HPP
