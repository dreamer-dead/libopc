/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include "opc_data_callback.hpp"
#include "opc_log.hpp"
#include "opc_memory.hpp"

namespace
{
#if LIBOPC_DEBUG_LOG
	void dump_clients_data(const OPCHANDLE* phClientItems, const VARIANT* pvValues, const HRESULT* pErrors,
	                       DWORD dwCount)
	{
		for (DWORD ii = 0; ii < dwCount; ++ii)
		{
			if (SUCCEEDED(pErrors[ii]))
			{
				DPRINT("hClient = 0x%lX ", static_cast<unsigned long>(phClientItems[ii]));

				switch (pvValues[ii].vt)
				{
				case VT_R4:
					DPRINT("%f\n", static_cast<double>(pvValues[ii].fltVal));
					break;
				case VT_I4:
					DPRINT("%ld\n", pvValues[ii].lVal);
					break;
				case VT_I2:
					DPRINT("%d\n", static_cast<int>(pvValues[ii].iVal));
					break;
				case VT_I1:
				{
					int v = pvValues[ii].bVal;
					DPRINT("%d\n", v);
				}
				break;
				default:
					DPRINT("\n");
					break;
				}
			}
		}
	}
#endif // LIBOPC_DEBUG_LOG
} // namespace

namespace opc
{
	data_callback::data_callback(group& grp) : owner_(grp) {}

	data_callback::~data_callback() = default;

// Disable unused parameter warnings in these methods.
// There are a LOT of unused parameters.
#pragma warning(push, 4)
#pragma warning(disable : 4100)

	STDMETHODIMP data_callback::OnDataChange(DWORD dwTransid, OPCHANDLE hGroup, HRESULT hrMasterquality,
	                                         HRESULT hrMastererror, DWORD dwCount, OPCHANDLE* phClientItems,
	                                         VARIANT* pvValues, WORD* pwQualities, FILETIME* pftTimeStamps,
	                                         HRESULT* pErrors)
	{
#if LIBOPC_DEBUG_LOG
		DPRINT("data_callback::OnDataChange( trans = %lu, hGroup = 0x%lX, count = %lu )\n",
		       static_cast<unsigned long>(dwTransid), static_cast<unsigned long>(hGroup),
		       static_cast<unsigned long>(dwCount));
		dump_clients_data(phClientItems, pvValues, pErrors, dwCount);
#endif // LIBOPC_DEBUG_LOG

		for (DWORD ii = 0; ii < dwCount; ++ii)
		{
			owner_.item_changed(dwTransid, phClientItems[ii], pvValues[ii], pftTimeStamps[ii], pwQualities[ii]);
		}

		return S_OK;
	}

	STDMETHODIMP data_callback::OnReadComplete(DWORD dwTransid, OPCHANDLE hGroup, HRESULT hrMasterquality,
	                                           HRESULT hrMastererror, DWORD dwCount, OPCHANDLE* phClientItems,
	                                           VARIANT* pvValues, WORD* pwQualities, FILETIME* pftTimeStamps,
	                                           HRESULT* pErrors)
	{
		DPRINT("data_callback::OnReadComplete\n");

		return S_OK;
	}

	STDMETHODIMP data_callback::OnWriteComplete(DWORD dwTransid, OPCHANDLE hGroup, HRESULT hrMastererr, DWORD dwCount,
	                                            OPCHANDLE* pClienthandles, HRESULT* pErrors)
	{
		DPRINT("data_callback::OnWriteComplete\n");

		return S_OK;
	}

	STDMETHODIMP data_callback::OnCancelComplete(DWORD dwTransid, OPCHANDLE hGroup)
	{
		DPRINT("data_callback::OnCancelComplete\n");

		return S_OK;
	}

	STDMETHODIMP data_callback::QueryInterface(REFIID iid, LPVOID* ppInterface)
	{
		if (ppInterface == nullptr)
		{
			return E_INVALIDARG;
		}

#if LIBOPC_DEBUG_LOG
		{
			cotask_holder<OLECHAR> str;
			if (SUCCEEDED(StringFromIID(iid, str.addr())))
			{
				DWPRINT(L"data_callback::QueryInterface( %ls )\n", str.get());
			}
		}
#endif

		if (iid == IID_IUnknown)
		{
			*ppInterface = static_cast<IUnknown*>(this);
		}
		else if (iid == IID_IOPCDataCallback)
		{
			*ppInterface = static_cast<IOPCDataCallback*>(this);
		}
		else
		{
			*ppInterface = nullptr;
			return E_NOINTERFACE;
		}

		AddRef();
		return S_OK;
	}

// Restore warnings.
#pragma warning(pop)

	STDMETHODIMP_(ULONG) data_callback::AddRef()
	{
		DPRINT("data_callback::AddRef\n");

		return CComObjectRoot::InternalAddRef();
	}

	STDMETHODIMP_(ULONG) data_callback::Release()
	{
		DPRINT("data_callback::Release\n");

		const ULONG ref = CComObjectRoot::InternalRelease();
		if (ref == 0)
		{
			delete this;
			return 0;
		}

		return ref;
	}
} // namespace opc
