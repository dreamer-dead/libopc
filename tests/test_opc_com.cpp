/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <gtest/gtest.h>

#include <atomic>
#include <cstring>
#include <memory>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

#include <atlbase.h>
#include <ocidl.h>

#include <opc/opc_exception.hpp>
#include <opc/opc_group.hpp>
#include <opc/opc_host.hpp>
#include <opc/opc_item.hpp>
#include <opc/opc_server.hpp>
#include "opc_data_callback.hpp"
#include "opc_local_host.hpp"
#include "opc_remote_host.hpp"

namespace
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
			VariantClear(&next_read_value);
			if (connection_point_)
			{
				connection_point_->Release();
			}
		}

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
			last_read_source = dwSource;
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
} // namespace

TEST(ComHostTest, LocalHostCreationAndUnsupportedVersion)
{
	std::unique_ptr<opc::host> host = opc::make_local_host();
	ASSERT_NE(host, nullptr);
	EXPECT_EQ(host->connect(L"NonExistent.OpcServer", opc::DA_10), nullptr);
}

TEST(ComHostTest, MakeHostRoutesLocalAddressesToLocalHost)
{
	std::unique_ptr<opc::host> h1 = opc::make_host(L"LOCALHOST");
	ASSERT_NE(h1, nullptr);
	EXPECT_EQ(h1->connect(L"NonExistent.OpcServer", opc::DA_10), nullptr);

	std::unique_ptr<opc::host> h2 = opc::make_host(L"127.0.0.1");
	ASSERT_NE(h2, nullptr);
	EXPECT_EQ(h2->connect(L"NonExistent.OpcServer", opc::DA_10), nullptr);
}

TEST(RemoteHostTest, TypeTraitsAndInvalidHostNameGuard)
{
	static_assert(!std::is_default_constructible_v<opc::remote_host>);
	static_assert(!std::is_copy_constructible_v<opc::remote_host>);
	static_assert(!std::is_copy_assignable_v<opc::remote_host>);
	static_assert(!std::is_move_constructible_v<opc::remote_host>);
	static_assert(!std::is_move_assignable_v<opc::remote_host>);

	try
	{
		opc::remote_host host(nullptr);
		FAIL() << "Expected opc_exception on null host name";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}

	try
	{
		opc::remote_host host(L"");
		FAIL() << "Expected opc_exception on empty host name";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}
}

TEST(LocalHostTest, TypeTraitsAndGuards)
{
	static_assert(std::is_default_constructible_v<opc::local_host>);
	static_assert(!std::is_copy_constructible_v<opc::local_host>);
	static_assert(!std::is_copy_assignable_v<opc::local_host>);
	static_assert(!std::is_move_constructible_v<opc::local_host>);
	static_assert(!std::is_move_assignable_v<opc::local_host>);

	opc::local_host host;
	EXPECT_EQ(host.connect(L"NonExistent.OpcServer", opc::DA_10), nullptr);

	try
	{
		host.connect(nullptr, opc::DA_20);
		FAIL() << "Expected opc_exception on null server name";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}

	try
	{
		host.connect(L"", opc::DA_20);
		FAIL() << "Expected opc_exception on empty server name";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}

	try
	{
		host.connect(L"NonExistent.OpcServer", opc::DA_20);
		FAIL() << "Expected opc_exception when server is not registered";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), REGDB_E_CLASSNOTREG);
	}
}

TEST(DaServerTest, GetStatusCopiesFields)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	EXPECT_EQ(server.get_server(), mock);

	opc::da_server::status status{};
	ASSERT_NO_THROW(server.get_status(status));

	EXPECT_EQ(status.start_time.dwLowDateTime, 1u);
	EXPECT_EQ(status.start_time.dwHighDateTime, 2u);
	EXPECT_EQ(status.current_time.dwLowDateTime, 3u);
	EXPECT_EQ(status.current_time.dwHighDateTime, 4u);
	EXPECT_EQ(status.last_update_time.dwLowDateTime, 5u);
	EXPECT_EQ(status.last_update_time.dwHighDateTime, 6u);
	EXPECT_EQ(status.server_state, OPC_STATUS_RUNNING);
	EXPECT_EQ(status.group_count, 3u);
	EXPECT_EQ(status.bandwidth, 100u);
	EXPECT_EQ(status.major_version, 2u);
	EXPECT_EQ(status.minor_version, 5u);
	EXPECT_EQ(status.build_number, 42u);
	EXPECT_STREQ(status.vendor_info, L"libopc-mock-vendor");
}

TEST(DaServerTest, GetStatusThrowsOnFailure)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	mock->get_status_hr = E_FAIL;
	server_com.Attach(mock);

	opc::da_server server(server_com);
	opc::da_server::status status{};
	try
	{
		server.get_status(status);
		FAIL() << "Expected opc_exception";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_FAIL);
	}
}

TEST(DaServerTest, TypeTraitsAndNullGuard)
{
	static_assert(!std::is_default_constructible_v<opc::da_server>);
	static_assert(!std::is_copy_constructible_v<opc::da_server>);
	static_assert(!std::is_copy_assignable_v<opc::da_server>);
	static_assert(std::is_nothrow_move_constructible_v<opc::da_server>);
	static_assert(std::is_nothrow_move_assignable_v<opc::da_server>);

	ATL::CComPtr<IOPCServer> empty;
	try
	{
		opc::da_server server(empty);
		FAIL() << "Expected opc_exception on null IOPCServer";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}
}

TEST(DaServerTest, MoveConstructionAndAssignment)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server original(std::move(server_com));
	EXPECT_EQ(original.get_server(), mock);

	opc::da_server moved(std::move(original));
	EXPECT_EQ(moved.get_server(), mock);
	EXPECT_EQ(original.get_server(), nullptr);

	ATL::CComPtr<IOPCServer> other_com;
	other_com.Attach(new MockOpcServer());
	opc::da_server target(std::move(other_com));
	target = std::move(moved);
	EXPECT_EQ(target.get_server(), mock);
	EXPECT_EQ(moved.get_server(), nullptr);

	opc::da_server::status status{};
	ASSERT_NO_THROW(target.get_status(status));
	EXPECT_EQ(status.server_state, OPC_STATUS_RUNNING);
}

TEST(GroupAndItemTest, AddGroupAddItemAndReadValue)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	{
		std::unique_ptr<opc::group> grp = server.add_group(L"GroupA", true, 250, 0.5f);
		ASSERT_NE(grp, nullptr);
		EXPECT_EQ(mock->last_added_group_name, L"GroupA");
		EXPECT_EQ(mock->last_added_group_active, TRUE);
		EXPECT_EQ(mock->last_added_update_rate, 250u);
		EXPECT_FLOAT_EQ(mock->last_added_deadband, 0.5f);

		opc::item* it = grp->add_item(L"Random.Int4", true);
		ASSERT_NE(it, nullptr);
		EXPECT_STREQ(it->name(), L"Random.Int4");
		EXPECT_EQ(it->client(), static_cast<OPCHANDLE>(reinterpret_cast<intptr_t>(it)));

		ASSERT_NE(mock->last_group, nullptr);
		mock->last_group->next_read_value.vt = VT_I4;
		mock->last_group->next_read_value.lVal = 9876;
		mock->last_group->next_read_quality = OPC_QUALITY_GOOD;
		mock->last_group->next_read_timestamp = {1001, 2002};

		opc::item::data value;
		ASSERT_NO_THROW(it->read(value, OPC_DS_DEVICE));
		EXPECT_EQ(mock->last_group->last_read_source, OPC_DS_DEVICE);
		ASSERT_EQ(value.value.vt, VT_I4);
		EXPECT_EQ(value.value.lVal, 9876);
		EXPECT_EQ(value.quality, OPC_QUALITY_GOOD);
		EXPECT_EQ(value.timestamp.dwLowDateTime, 1001u);
		EXPECT_EQ(value.timestamp.dwHighDateTime, 2002u);
	}

	EXPECT_EQ(mock->remove_group_calls, 1);
	EXPECT_EQ(mock->removed_group_handle, 77u);
	EXPECT_EQ(mock->removed_group_force, TRUE);
}

TEST(GroupAndItemTest, ErrorPropagationOnAddGroupAddItemAndRead)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);

	mock->add_group_hr = E_ACCESSDENIED;
	EXPECT_THROW(server.add_group(L"BadGroup", true, 100, 0.0f), opc::opc_exception);

	mock->add_group_hr = S_OK;
	std::unique_ptr<opc::group> grp = server.add_group(L"GoodGroup", true, 100, 0.0f);
	ASSERT_NE(mock->last_group, nullptr);

	mock->last_group->add_items_hr = E_FAIL;
	EXPECT_THROW(grp->add_item(L"FailTopLevel", true), opc::opc_exception);

	mock->last_group->add_items_hr = S_FALSE;
	mock->last_group->add_items_item_hr = E_INVALIDARG;
	try
	{
		grp->add_item(L"FailPerItem", true);
		FAIL() << "Expected opc_exception on per-item AddItems failure";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}

	mock->last_group->add_items_hr = S_OK;
	mock->last_group->add_items_item_hr = S_OK;
	opc::item* it = grp->add_item(L"ValidItem", true);
	ASSERT_NE(it, nullptr);

	mock->last_group->read_hr = E_FAIL;
	opc::item::data out;
	EXPECT_THROW(it->read(out, OPC_DS_CACHE), opc::opc_exception);

	mock->last_group->read_hr = S_FALSE;
	mock->last_group->read_item_hr = E_ACCESSDENIED;
	try
	{
		it->read(out, OPC_DS_CACHE);
		FAIL() << "Expected opc_exception on per-item read failure";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_ACCESSDENIED);
	}
}

TEST(GroupAndItemTest, GroupSurvivesDaServerDestruction)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	auto server = std::make_unique<opc::da_server>(server_com);
	std::unique_ptr<opc::group> grp = server->add_group(L"LongLivedGroup", true, 100, 0.0f);
	ASSERT_NE(grp, nullptr);

	// Destroy da_server while group is still alive; group holds its own COM reference.
	server.reset();

	opc::item* it = grp->add_item(L"Tag.Value", true);
	ASSERT_NE(it, nullptr);
	mock->last_group->next_read_value.vt = VT_I4;
	mock->last_group->next_read_value.lVal = 42;

	opc::item::data out;
	ASSERT_NO_THROW(it->read(out, OPC_DS_CACHE));
	EXPECT_EQ(out.value.lVal, 42);

	grp.reset();
	EXPECT_EQ(mock->remove_group_calls, 1);
}

TEST(GroupAndItemTest, ThrowsOnNullServerPointer)
{
	try
	{
		opc::group grp(L"Bad", true, 100, 0.0f, nullptr);
		FAIL() << "Expected opc_exception on null IOPCServer";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}
}

TEST(GroupAndItemTest, TypeTraitsNullGuardsAndIdempotentRemove)
{
	static_assert(!std::is_default_constructible_v<opc::group>);
	static_assert(!std::is_copy_constructible_v<opc::group>);
	static_assert(!std::is_copy_assignable_v<opc::group>);
	static_assert(!std::is_move_constructible_v<opc::group>);
	static_assert(!std::is_move_assignable_v<opc::group>);

	static_assert(!std::is_default_constructible_v<opc::item>);
	static_assert(!std::is_copy_constructible_v<opc::item>);
	static_assert(!std::is_copy_assignable_v<opc::item>);
	static_assert(!std::is_move_constructible_v<opc::item>);
	static_assert(!std::is_move_assignable_v<opc::item>);

	static_assert(!std::is_copy_constructible_v<opc::item_data_changed>);
	static_assert(!std::is_copy_assignable_v<opc::item_data_changed>);
	static_assert(!std::is_move_constructible_v<opc::item_data_changed>);
	static_assert(!std::is_move_assignable_v<opc::item_data_changed>);

	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);

	try
	{
		(void)server.add_group(nullptr, true, 100, 0.0f);
		FAIL() << "Expected opc_exception on null group name";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}

	// Empty group name is allowed in OPC DA (server generates a unique name).
	std::unique_ptr<opc::group> grp = server.add_group(L"", true, 100, 0.0f);
	ASSERT_NE(grp, nullptr);

	try
	{
		grp->add_item(nullptr, true);
		FAIL() << "Expected opc_exception on null item name";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}

	try
	{
		grp->add_item(L"", true);
		FAIL() << "Expected opc_exception on empty item name";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}

	try
	{
		grp->enable_callback(nullptr);
		FAIL() << "Expected opc_exception on null callback";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), E_INVALIDARG);
	}

	// Explicit remove followed by destructor should call RemoveGroup only once.
	grp->remove(false);
	grp.reset();
	EXPECT_EQ(mock->remove_group_calls, 1);
	EXPECT_EQ(mock->removed_group_force, FALSE);
}

TEST(DataCallbackTest, EnableCallbackReceivesOnDataChange)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	std::unique_ptr<opc::group> grp = server.add_group(L"CallbackGroup", true, 100, 0.0f);
	opc::item* it = grp->add_item(L"Sensor.Temp", true);
	ASSERT_NE(it, nullptr);

	RecordingDataChanged listener;
	ASSERT_NO_THROW(grp->enable_callback(&listener));

	MockConnectionPoint* cp = mock->last_group->connection_point();
	ASSERT_NE(cp->advised_sink.p, nullptr);

	OPCHANDLE client_handle = it->client();
	VARIANT val;
	VariantInit(&val);
	val.vt = VT_I4;
	val.lVal = 256;
	WORD quality = OPC_QUALITY_GOOD;
	FILETIME ts{333, 444};
	HRESULT err = S_OK;

	HRESULT hr = cp->advised_sink->OnDataChange(1, 77, S_OK, S_OK, 1, &client_handle, &val, &quality, &ts, &err);
	EXPECT_EQ(hr, S_OK);

	EXPECT_EQ(listener.calls, 1);
	EXPECT_EQ(listener.last_item, it);
	EXPECT_EQ(listener.last_int_value, 256);
	EXPECT_EQ(listener.last_quality, OPC_QUALITY_GOOD);
	EXPECT_EQ(listener.last_timestamp.dwLowDateTime, 333u);
	EXPECT_EQ(listener.last_timestamp.dwHighDateTime, 444u);

	grp->disable_callback();
	EXPECT_TRUE(cp->unadvised);
	EXPECT_EQ(cp->advised_sink.p, nullptr);
}

TEST(DataCallbackTest, FailedAdviseAfterQueryInterfaceDoesNotDoubleFree)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	std::unique_ptr<opc::group> grp = server.add_group(L"FailAdviseGroup", true, 100, 0.0f);

	MockConnectionPoint* cp = mock->last_group->connection_point();
	cp->fail_after_qi = true;
	cp->advise_hr = CONNECT_E_ADVISELIMIT;

	RecordingDataChanged listener;
	try
	{
		grp->enable_callback(&listener);
		FAIL() << "Expected opc_exception when AtlAdvise fails";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), CONNECT_E_ADVISELIMIT);
	}

	EXPECT_EQ(cp->advised_sink.p, nullptr);
	EXPECT_FALSE(cp->unadvised);
}

TEST(DataCallbackTest, DestructorUnadvisesCallback)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	std::unique_ptr<opc::group> grp = server.add_group(L"DtorUnadviseGroup", true, 100, 0.0f);

	MockConnectionPoint* cp = mock->last_group->connection_point();
	ATL::CComPtr<IConnectionPoint> keep_cp_alive(cp);

	RecordingDataChanged listener;
	ASSERT_NO_THROW(grp->enable_callback(&listener));
	ASSERT_NE(cp->advised_sink.p, nullptr);
	EXPECT_FALSE(cp->unadvised);

	grp.reset();
	EXPECT_TRUE(cp->unadvised);
	EXPECT_EQ(cp->advised_sink.p, nullptr);
}

TEST(DataCallbackTest, EnableCallbackUnkAdvisesAndUnadvises)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	std::unique_ptr<opc::group> grp = server.add_group(L"UnkCallbackGroup", true, 100, 0.0f);

	EXPECT_THROW(grp->enable_callback_unk(nullptr), opc::opc_exception);

	ATL::CComPtr<IOPCDataCallback> cb(new opc::data_callback(*grp));

	ASSERT_NO_THROW(grp->enable_callback_unk(static_cast<IUnknown*>(cb.p)));

	MockConnectionPoint* cp = mock->last_group->connection_point();
	ASSERT_NE(cp->advised_sink.p, nullptr);
	EXPECT_FALSE(cp->unadvised);

	ASSERT_NO_THROW(grp->disable_callback());
	EXPECT_TRUE(cp->unadvised);
	EXPECT_EQ(cp->advised_sink.p, nullptr);
}
