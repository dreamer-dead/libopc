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
#include <memory>
#include <string>
#include <vector>

#include <atlbase.h>
#include <objbase.h>

#include <opc/opc_exception.hpp>
#include <opc/opc_group.hpp>
#include <opc/opc_host.hpp>
#include <opc/opc_item.hpp>
#include <opc/opc_server.hpp>

#include "mock_opc_server.hpp"

namespace
{
	using test_support::MockConnectionPoint;
	using test_support::MockOpcServer;
	using test_support::RecordingDataChanged;

	class MockOpcClassFactory final : public IClassFactory
	{
	public:
		int create_instance_calls = 0;
		MockOpcServer* last_server = nullptr;
		std::wstring vendor_info = L"libopc-com-integration-server";

		HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override
		{
			if (!ppv)
			{
				return E_POINTER;
			}
			if (riid == IID_IUnknown || riid == IID_IClassFactory)
			{
				*ppv = static_cast<IClassFactory*>(this);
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

		HRESULT STDMETHODCALLTYPE CreateInstance(IUnknown* pUnkOuter, REFIID riid, void** ppv) override
		{
			if (!ppv)
			{
				return E_POINTER;
			}
			*ppv = nullptr;
			if (pUnkOuter != nullptr)
			{
				return CLASS_E_NOAGGREGATION;
			}

			++create_instance_calls;
			auto* srv = new MockOpcServer();
			srv->vendor_info = vendor_info;
			last_server = srv;

			const HRESULT hr = srv->QueryInterface(riid, ppv);
			srv->Release();
			return hr;
		}

		HRESULT STDMETHODCALLTYPE LockServer(BOOL /*fLock*/) override { return S_OK; }

	private:
		std::atomic<ULONG> ref_count_{1};
	};

	std::wstring guid_to_string(const GUID& guid)
	{
		WCHAR buffer[64]{};
		const int len = ::StringFromGUID2(guid, buffer, static_cast<int>(sizeof(buffer) / sizeof(buffer[0])));
		return len > 0 ? std::wstring(buffer) : std::wstring();
	}

	LSTATUS set_hkcu_default_value(const std::wstring& subkey, const std::wstring& value)
	{
		HKEY key = nullptr;
		LSTATUS st = ::RegCreateKeyExW(HKEY_CURRENT_USER, subkey.c_str(), 0, nullptr, REG_OPTION_NON_VOLATILE,
		                               KEY_WRITE, nullptr, &key, nullptr);
		if (st != ERROR_SUCCESS)
		{
			return st;
		}
		if (!value.empty())
		{
			const DWORD bytes = static_cast<DWORD>((value.size() + 1) * sizeof(WCHAR));
			st = ::RegSetValueExW(key, nullptr, 0, REG_SZ, reinterpret_cast<const BYTE*>(value.c_str()), bytes);
		}
		::RegCloseKey(key);
		return st;
	}

	class ScopedComServerRegistration
	{
	public:
		ScopedComServerRegistration(const CLSID& clsid, std::wstring prog_id, const std::vector<CATID>& categories)
		    : clsid_str_(guid_to_string(clsid)), prog_id_(std::move(prog_id))
		{
			const std::wstring clsid_key = L"Software\\Classes\\CLSID\\" + clsid_str_;
			const std::wstring progid_key = L"Software\\Classes\\" + prog_id_;

			EXPECT_EQ(set_hkcu_default_value(clsid_key, prog_id_), ERROR_SUCCESS);
			EXPECT_EQ(set_hkcu_default_value(clsid_key + L"\\ProgID", prog_id_), ERROR_SUCCESS);
			EXPECT_EQ(set_hkcu_default_value(progid_key, prog_id_), ERROR_SUCCESS);
			EXPECT_EQ(set_hkcu_default_value(progid_key + L"\\CLSID", clsid_str_), ERROR_SUCCESS);

			for (const CATID& cat : categories)
			{
				const std::wstring cat_key = clsid_key + L"\\Implemented Categories\\" + guid_to_string(cat);
				EXPECT_EQ(set_hkcu_default_value(cat_key, L""), ERROR_SUCCESS);
			}

			factory_ = new MockOpcClassFactory();
			const HRESULT hr =
			    ::CoRegisterClassObject(clsid, factory_, CLSCTX_LOCAL_SERVER, REGCLS_MULTIPLEUSE, &reg_cookie_);
			EXPECT_EQ(hr, S_OK);
		}

		~ScopedComServerRegistration()
		{
			if (reg_cookie_ != 0)
			{
				::CoRevokeClassObject(reg_cookie_);
			}
			if (factory_ != nullptr)
			{
				factory_->Release();
			}
			::RegDeleteTreeW(HKEY_CURRENT_USER, (L"Software\\Classes\\CLSID\\" + clsid_str_).c_str());
			::RegDeleteTreeW(HKEY_CURRENT_USER, (L"Software\\Classes\\" + prog_id_).c_str());
		}

		ScopedComServerRegistration(const ScopedComServerRegistration&) = delete;
		ScopedComServerRegistration& operator=(const ScopedComServerRegistration&) = delete;

		MockOpcClassFactory* factory() const { return factory_; }

	private:
		std::wstring clsid_str_;
		std::wstring prog_id_;
		MockOpcClassFactory* factory_ = nullptr;
		DWORD reg_cookie_ = 0;
	};
} // namespace

TEST(ComIntegrationTest, LocalHostConnectsAndRunsFullDa20Lifecycle)
{
	// {A4B6C7D8-1122-4334-9556-778899AABB01}
	constexpr CLSID test_clsid = {0xa4b6c7d8, 0x1122, 0x4334, {0x95, 0x56, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0x01}};
	const std::wstring prog_id = L"LibOpc.IntegrationTest.DA20.1";

	ScopedComServerRegistration reg(test_clsid, prog_id, {IID_CATID_OPCDAServer20});

	std::unique_ptr<opc::host> host = opc::make_local_host();
	ASSERT_NE(host, nullptr);

	std::unique_ptr<opc::da_server> server = host->connect(prog_id.c_str(), opc::DA_20);
	ASSERT_NE(server, nullptr);
	EXPECT_EQ(reg.factory()->create_instance_calls, 1);
	ASSERT_NE(reg.factory()->last_server, nullptr);

	opc::da_server::status status{};
	ASSERT_NO_THROW(server->get_status(status));
	EXPECT_EQ(status.server_state, OPC_STATUS_RUNNING);
	EXPECT_STREQ(status.vendor_info, L"libopc-com-integration-server");

	std::unique_ptr<opc::group> grp = server->add_group(L"IntegrationGroup", true, 100, 0.0f);
	ASSERT_NE(grp, nullptr);
	ASSERT_NE(reg.factory()->last_server->last_group, nullptr);

	std::shared_ptr<opc::item> it = grp->add_item(L"Plant.Temperature", true);
	ASSERT_NE(it, nullptr);
	EXPECT_STREQ(it->name(), L"Plant.Temperature");

	// Read integer value through real COM object.
	reg.factory()->last_server->last_group->next_read_value.vt = VT_I4;
	reg.factory()->last_server->last_group->next_read_value.lVal = 420;
	opc::item::data read_val;
	ASSERT_NO_THROW(it->read(read_val, OPC_DS_DEVICE));
	ASSERT_EQ(read_val.value.vt, VT_I4);
	EXPECT_EQ(read_val.value.lVal, 420);

	// Advise callback, deliver simulated OnDataChange, and verify Unadvise.
	RecordingDataChanged listener;
	ASSERT_NO_THROW(grp->enable_callback(&listener));

	MockConnectionPoint* cp = reg.factory()->last_server->last_group->connection_point();
	ASSERT_NE(cp->advised_sink.p, nullptr);

	OPCHANDLE client_handle = it->client();
	VARIANT update_val;
	VariantInit(&update_val);
	update_val.vt = VT_I4;
	update_val.lVal = 512;
	WORD quality = OPC_QUALITY_GOOD;
	FILETIME ts{900, 1000};
	HRESULT err = S_OK;

	EXPECT_EQ(cp->advised_sink->OnDataChange(1, 77, S_OK, S_OK, 1, &client_handle, &update_val, &quality, &ts, &err),
	          S_OK);
	EXPECT_EQ(listener.calls, 1);
	EXPECT_EQ(listener.last_item, it.get());
	EXPECT_EQ(listener.last_int_value, 512);
	EXPECT_EQ(listener.last_quality, OPC_QUALITY_GOOD);

	ASSERT_NO_THROW(grp->disable_callback());
	EXPECT_TRUE(cp->unadvised);
	EXPECT_EQ(cp->advised_sink.p, nullptr);
}

TEST(ComIntegrationTest, MakeHostLocalhostAndLoopbackConnectOverDa30)
{
	// {A4B6C7D8-1122-4334-9556-778899AABB02}
	constexpr CLSID test_clsid = {0xa4b6c7d8, 0x1122, 0x4334, {0x95, 0x56, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0x02}};
	const std::wstring prog_id = L"LibOpc.IntegrationTest.DA30.1";

	ScopedComServerRegistration reg(test_clsid, prog_id, {IID_CATID_OPCDAServer30});

	for (LPCOLESTR addr : {L"localhost", L"127.0.0.1"})
	{
		std::unique_ptr<opc::host> host = opc::make_host(addr);
		ASSERT_NE(host, nullptr);

		std::unique_ptr<opc::da_server> server = host->connect(prog_id.c_str(), opc::DA_30);
		ASSERT_NE(server, nullptr);

		opc::da_server::status status{};
		ASSERT_NO_THROW(server->get_status(status));
		EXPECT_EQ(status.server_state, OPC_STATUS_RUNNING);
	}

	EXPECT_EQ(reg.factory()->create_instance_calls, 2);
}

TEST(ComIntegrationTest, Da20ServerIsNotMatchedWhenConnectingWithDa30)
{
	// {A4B6C7D8-1122-4334-9556-778899AABB03}
	constexpr CLSID test_clsid = {0xa4b6c7d8, 0x1122, 0x4334, {0x95, 0x56, 0x77, 0x88, 0x99, 0xaa, 0xbb, 0x03}};
	const std::wstring prog_id = L"LibOpc.IntegrationTest.DA20Only.1";

	ScopedComServerRegistration reg(test_clsid, prog_id, {IID_CATID_OPCDAServer20});

	std::unique_ptr<opc::host> host = opc::make_local_host();
	ASSERT_NE(host, nullptr);

	EXPECT_NE(host->connect(prog_id.c_str(), opc::DA_20), nullptr);

	try
	{
		(void)host->connect(prog_id.c_str(), opc::DA_30);
		FAIL() << "Expected REGDB_E_CLASSNOTREG when server only implements DA 2.0";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), REGDB_E_CLASSNOTREG);
	}
}
