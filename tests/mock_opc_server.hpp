/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#ifndef LIBOPC_TESTS_MOCK_OPC_SERVER_HPP
#define LIBOPC_TESTS_MOCK_OPC_SERVER_HPP

#include <atomic>
#include <cstring>
#include <string>
#include <vector>

#include <atlbase.h>
#include <ocidl.h>

#include <opc/opc_item.hpp>

namespace test_support
{
	class MockConnectionPoint final : public IConnectionPoint
	{
	public:
		ATL::CComPtr<IOPCDataCallback> advised_sink;
		DWORD last_cookie = 0;
		bool unadvised = false;
		bool fail_after_qi = false;
		HRESULT advise_hr = S_OK;
		HRESULT unadvise_hr = S_OK;

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
		{
			if (!ppv)
			{
				return E_POINTER;
			}
			if (riid == IID_IUnknown || riid == IID_IConnectionPoint)
			{
				*ppv = static_cast<IConnectionPoint*>(this);
				AddRef();
				return S_OK;
			}
			*ppv = nullptr;
			return E_NOINTERFACE;
		}

		ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_count_; }

		ULONG STDMETHODCALLTYPE Release() override
		{
			const ULONG count = --ref_count_;
			if (count == 0)
			{
				delete this;
			}
			return count;
		}

		HRESULT STDMETHODCALLTYPE GetConnectionInterface(IID* pIID) override
		{
			if (!pIID)
			{
				return E_POINTER;
			}
			*pIID = IID_IOPCDataCallback;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE GetConnectionPointContainer(IConnectionPointContainer** ppCPC) override
		{
			if (!ppCPC)
			{
				return E_POINTER;
			}
			*ppCPC = nullptr;
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE Advise(IUnknown* pUnkSink, DWORD* pdwCookie) override
		{
			if (!pUnkSink || !pdwCookie)
			{
				return E_POINTER;
			}
			ATL::CComPtr<IOPCDataCallback> callback;
			HRESULT hr = pUnkSink->QueryInterface(IID_IOPCDataCallback, reinterpret_cast<void**>(&callback));
			if (FAILED(hr))
			{
				return CONNECT_E_CANNOTCONNECT;
			}
			if (fail_after_qi)
			{
				// Releases the temporary QI reference on scope exit before returning failure.
				return FAILED(advise_hr) ? advise_hr : E_FAIL;
			}
			if (FAILED(advise_hr))
			{
				return advise_hr;
			}
			advised_sink = callback;
			last_cookie = 42;
			*pdwCookie = last_cookie;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE Unadvise(DWORD dwCookie) override
		{
			if (FAILED(unadvise_hr))
			{
				return unadvise_hr;
			}
			if (dwCookie != last_cookie)
			{
				return CONNECT_E_NOCONNECTION;
			}
			advised_sink.Release();
			unadvised = true;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE EnumConnections(IEnumConnections** ppEnum) override
		{
			if (!ppEnum)
			{
				return E_POINTER;
			}
			*ppEnum = nullptr;
			return E_NOTIMPL;
		}

	private:
		std::atomic<ULONG> ref_count_{1};
	};

	class MockOpcGroup final : public IOPCGroupStateMgt,
	                           public IOPCSyncIO,
	                           public IOPCItemMgt,
	                           public IConnectionPointContainer
	{
	public:
		MockOpcGroup() : connection_point_(new MockConnectionPoint())
		{
			VariantInit(&next_read_value);
			next_read_value.vt = VT_I4;
			next_read_value.lVal = 0;
		}

		~MockOpcGroup()
		{
			if (destroyed_flag)
			{
				*destroyed_flag = true;
			}
			VariantClear(&next_read_value);
			if (connection_point_)
			{
				connection_point_->Release();
			}
		}

		bool* destroyed_flag = nullptr;
		bool removed = false;
		int read_calls = 0;
		HRESULT add_items_hr = S_OK;
		HRESULT add_items_item_hr = S_OK;
		HRESULT read_hr = S_OK;
		HRESULT read_item_hr = S_OK;
		OPCHANDLE next_server_handle = 100;
		VARIANT next_read_value{};
		WORD next_read_quality = OPC_QUALITY_GOOD;
		FILETIME next_read_timestamp{111, 222};
		OPCDATASOURCE last_read_source = OPC_DS_CACHE;
		std::vector<std::wstring> added_item_names;
		std::vector<OPCHANDLE> added_client_handles;

		MockConnectionPoint* connection_point() const { return connection_point_; }

		// IUnknown
		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
		{
			if (!ppv)
			{
				return E_POINTER;
			}
			if (riid == IID_IUnknown || riid == IID_IOPCGroupStateMgt)
			{
				*ppv = static_cast<IOPCGroupStateMgt*>(this);
			}
			else if (riid == IID_IOPCSyncIO)
			{
				*ppv = static_cast<IOPCSyncIO*>(this);
			}
			else if (riid == IID_IOPCItemMgt)
			{
				*ppv = static_cast<IOPCItemMgt*>(this);
			}
			else if (riid == IID_IConnectionPointContainer)
			{
				*ppv = static_cast<IConnectionPointContainer*>(this);
			}
			else
			{
				*ppv = nullptr;
				return E_NOINTERFACE;
			}
			AddRef();
			return S_OK;
		}

		ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_count_; }

		ULONG STDMETHODCALLTYPE Release() override
		{
			const ULONG count = --ref_count_;
			if (count == 0)
			{
				delete this;
			}
			return count;
		}

		// IOPCGroupStateMgt
		HRESULT STDMETHODCALLTYPE GetState(DWORD*, BOOL*, LPWSTR*, LONG*, FLOAT*, DWORD*, OPCHANDLE*,
		                                   OPCHANDLE*) override
		{
			return E_NOTIMPL;
		}
		HRESULT STDMETHODCALLTYPE SetState(DWORD*, DWORD*, BOOL*, LONG*, FLOAT*, DWORD*, OPCHANDLE*) override
		{
			return E_NOTIMPL;
		}
		HRESULT STDMETHODCALLTYPE SetName(LPCWSTR) override { return E_NOTIMPL; }
		HRESULT STDMETHODCALLTYPE CloneGroup(LPCWSTR, REFIID, LPUNKNOWN*) override { return E_NOTIMPL; }

		// IOPCSyncIO
		HRESULT STDMETHODCALLTYPE Read(OPCDATASOURCE dwSource, DWORD dwCount, OPCHANDLE* phServer,
		                               OPCITEMSTATE** ppItemValues, HRESULT** ppErrors) override
		{
			++read_calls;
			last_read_source = dwSource;
			if (removed)
			{
				return RPC_E_DISCONNECTED;
			}
			if (FAILED(read_hr))
			{
				return read_hr;
			}
			*ppItemValues = static_cast<OPCITEMSTATE*>(::CoTaskMemAlloc(sizeof(OPCITEMSTATE) * dwCount));
			*ppErrors = static_cast<HRESULT*>(::CoTaskMemAlloc(sizeof(HRESULT) * dwCount));
			for (DWORD i = 0; i < dwCount; ++i)
			{
				std::memset(&(*ppItemValues)[i], 0, sizeof(OPCITEMSTATE));
				(*ppItemValues)[i].hClient = phServer[i];
				(*ppItemValues)[i].ftTimeStamp = next_read_timestamp;
				(*ppItemValues)[i].wQuality = next_read_quality;
				VariantInit(&(*ppItemValues)[i].vDataValue);
				VariantCopy(&(*ppItemValues)[i].vDataValue, &next_read_value);
				(*ppErrors)[i] = read_item_hr;
			}
			return read_hr;
		}

		HRESULT STDMETHODCALLTYPE Write(DWORD, OPCHANDLE*, VARIANT*, HRESULT**) override { return E_NOTIMPL; }

		// IOPCItemMgt
		HRESULT STDMETHODCALLTYPE AddItems(DWORD dwCount, OPCITEMDEF* pItemArray, OPCITEMRESULT** ppAddResults,
		                                   HRESULT** ppErrors) override
		{
			if (FAILED(add_items_hr))
			{
				return add_items_hr;
			}
			*ppAddResults = static_cast<OPCITEMRESULT*>(::CoTaskMemAlloc(sizeof(OPCITEMRESULT) * dwCount));
			*ppErrors = static_cast<HRESULT*>(::CoTaskMemAlloc(sizeof(HRESULT) * dwCount));
			for (DWORD i = 0; i < dwCount; ++i)
			{
				added_item_names.emplace_back(pItemArray[i].szItemID);
				added_client_handles.push_back(pItemArray[i].hClient);

				std::memset(&(*ppAddResults)[i], 0, sizeof(OPCITEMRESULT));
				(*ppAddResults)[i].hServer = next_server_handle++;
				(*ppAddResults)[i].vtCanonicalDataType = VT_I4;
				(*ppAddResults)[i].dwAccessRights = OPC_READABLE;
				(*ppAddResults)[i].pBlob = nullptr;
				(*ppAddResults)[i].dwBlobSize = 0;
				(*ppErrors)[i] = add_items_item_hr;
			}
			return add_items_hr;
		}

		HRESULT STDMETHODCALLTYPE ValidateItems(DWORD, OPCITEMDEF*, BOOL, OPCITEMRESULT**, HRESULT**) override
		{
			return E_NOTIMPL;
		}
		HRESULT STDMETHODCALLTYPE RemoveItems(DWORD, OPCHANDLE*, HRESULT**) override { return E_NOTIMPL; }
		HRESULT STDMETHODCALLTYPE SetActiveState(DWORD, OPCHANDLE*, BOOL, HRESULT**) override { return E_NOTIMPL; }
		HRESULT STDMETHODCALLTYPE SetClientHandles(DWORD, OPCHANDLE*, OPCHANDLE*, HRESULT**) override
		{
			return E_NOTIMPL;
		}
		HRESULT STDMETHODCALLTYPE SetDatatypes(DWORD, OPCHANDLE*, VARTYPE*, HRESULT**) override { return E_NOTIMPL; }
		HRESULT STDMETHODCALLTYPE CreateEnumerator(REFIID, LPUNKNOWN*) override { return E_NOTIMPL; }

		// IConnectionPointContainer
		HRESULT STDMETHODCALLTYPE EnumConnectionPoints(IEnumConnectionPoints** ppEnum) override
		{
			if (!ppEnum)
			{
				return E_POINTER;
			}
			*ppEnum = nullptr;
			return E_NOTIMPL;
		}

		HRESULT STDMETHODCALLTYPE FindConnectionPoint(REFIID riid, IConnectionPoint** ppCP) override
		{
			if (!ppCP)
			{
				return E_POINTER;
			}
			if (riid == IID_IOPCDataCallback)
			{
				connection_point_->AddRef();
				*ppCP = connection_point_;
				return S_OK;
			}
			*ppCP = nullptr;
			return CONNECT_E_NOCONNECTION;
		}

	private:
		std::atomic<ULONG> ref_count_{1};
		MockConnectionPoint* connection_point_;
	};

	class MockOpcServer final : public IOPCServer
	{
	public:
		HRESULT get_status_hr = S_OK;
		HRESULT add_group_hr = S_OK;
		std::wstring vendor_info = L"libopc-mock-vendor";
		DWORD group_count = 3;
		DWORD bandwidth = 100;
		WORD major_version = 2;
		WORD minor_version = 5;
		WORD build_number = 42;

		std::wstring last_added_group_name;
		BOOL last_added_group_active = FALSE;
		DWORD last_added_update_rate = 0;
		FLOAT last_added_deadband = 0.0f;
		OPCHANDLE removed_group_handle = 0;
		BOOL removed_group_force = FALSE;
		int remove_group_calls = 0;

		MockOpcGroup* last_group = nullptr;

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
		{
			if (!ppv)
			{
				return E_POINTER;
			}
			if (riid == IID_IUnknown || riid == IID_IOPCServer)
			{
				*ppv = static_cast<IOPCServer*>(this);
				AddRef();
				return S_OK;
			}
			*ppv = nullptr;
			return E_NOINTERFACE;
		}

		ULONG STDMETHODCALLTYPE AddRef() override { return ++ref_count_; }

		ULONG STDMETHODCALLTYPE Release() override
		{
			const ULONG count = --ref_count_;
			if (count == 0)
			{
				delete this;
			}
			return count;
		}

		HRESULT STDMETHODCALLTYPE AddGroup(LPCWSTR szName, BOOL bActive, DWORD dwRequestedUpdateRate,
		                                   OPCHANDLE /*hClientGroup*/, LONG* /*pTimeBias*/, FLOAT* pPercentDeadband,
		                                   DWORD /*dwLCID*/, OPCHANDLE* phServerGroup, DWORD* pRevisedUpdateRate,
		                                   REFIID riid, LPUNKNOWN* ppUnk) override
		{
			if (FAILED(add_group_hr))
			{
				return add_group_hr;
			}

			last_added_group_name = szName ? szName : L"";
			last_added_group_active = bActive;
			last_added_update_rate = dwRequestedUpdateRate;
			last_added_deadband = pPercentDeadband ? *pPercentDeadband : 0.0f;

			*phServerGroup = 77;
			*pRevisedUpdateRate = dwRequestedUpdateRate;

			MockOpcGroup* grp = new MockOpcGroup();
			last_group = grp;
			HRESULT hr = grp->QueryInterface(riid, reinterpret_cast<void**>(ppUnk));
			grp->Release();
			return hr;
		}

		HRESULT STDMETHODCALLTYPE GetErrorString(HRESULT, LCID, LPWSTR*) override { return E_NOTIMPL; }
		HRESULT STDMETHODCALLTYPE GetGroupByName(LPCWSTR, REFIID, LPUNKNOWN*) override { return E_NOTIMPL; }

		HRESULT STDMETHODCALLTYPE GetStatus(OPCSERVERSTATUS** ppServerStatus) override
		{
			if (FAILED(get_status_hr))
			{
				return get_status_hr;
			}
			OPCSERVERSTATUS* st = static_cast<OPCSERVERSTATUS*>(::CoTaskMemAlloc(sizeof(OPCSERVERSTATUS)));
			std::memset(st, 0, sizeof(OPCSERVERSTATUS));
			st->ftStartTime = {1, 2};
			st->ftCurrentTime = {3, 4};
			st->ftLastUpdateTime = {5, 6};
			st->dwServerState = OPC_STATUS_RUNNING;
			st->dwGroupCount = group_count;
			st->dwBandWidth = bandwidth;
			st->wMajorVersion = major_version;
			st->wMinorVersion = minor_version;
			st->wBuildNumber = build_number;

			const size_t bytes = (vendor_info.size() + 1) * sizeof(WCHAR);
			st->szVendorInfo = static_cast<LPWSTR>(::CoTaskMemAlloc(bytes));
			std::memcpy(st->szVendorInfo, vendor_info.c_str(), bytes);

			*ppServerStatus = st;
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE RemoveGroup(OPCHANDLE hServerGroup, BOOL bForce) override
		{
			++remove_group_calls;
			removed_group_handle = hServerGroup;
			removed_group_force = bForce;
			if (last_group)
			{
				last_group->removed = true;
			}
			return S_OK;
		}

		HRESULT STDMETHODCALLTYPE CreateGroupEnumerator(OPCENUMSCOPE, REFIID, LPUNKNOWN*) override { return E_NOTIMPL; }

	private:
		std::atomic<ULONG> ref_count_{1};
	};

	class RecordingDataChanged final : public opc::item_data_changed
	{
	public:
		int calls = 0;
		opc::item* last_item = nullptr;
		LONG last_int_value = 0;
		WORD last_quality = 0;
		FILETIME last_timestamp{};

		void data_changed(opc::item* it, const opc::item::data& update) override
		{
			++calls;
			last_item = it;
			last_quality = update.quality;
			last_timestamp = update.timestamp;
			if (update.value.vt == VT_I4)
			{
				last_int_value = update.value.lVal;
			}
		}
	};
} // namespace test_support

#endif // LIBOPC_TESTS_MOCK_OPC_SERVER_HPP
