/**
 * libopc - Windows/C++ library for OPC DA COM interfaces
 * Copyright (c) 2012-present, dreamer.dead
 *
 * This source code is licensed as defined by the LICENSE file found in the
 * root directory of this source tree.
 *
 * SPDX-License-Identifier: MIT
 */

#include <chrono>
#include <cmath>
#include <condition_variable>
#include <cstddef>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <gtest/gtest.h>

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include <opc/opc_exception.hpp>
#include <opc/opc_group.hpp>
#include <opc/opc_host.hpp>
#include <opc/opc_item.hpp>
#include <opc/opc_server.hpp>

namespace
{
	std::wstring get_test_prog_id()
	{
		WCHAR buffer[256] = {};
		const DWORD length = ::GetEnvironmentVariableW(L"LIBOPC_TEST_PROGID", buffer, 256);
		if (length > 0 && length < 256)
		{
			return std::wstring(buffer, length);
		}
		return L"OPC.LightOPC-exe";
	}

	class LiveDataChangedSink : public opc::item_data_changed
	{
	public:
		struct Update
		{
			opc::item* item_ptr = nullptr;
			opc::item::data data;
		};

		void data_changed(opc::item* it, const opc::item::data& update) override
		{
			{
				std::lock_guard<std::mutex> lock(mutex_);
				updates_.push_back(Update{it, update});
			}
			cv_.notify_all();
		}

		std::vector<Update> wait_for_distinct_doubles(opc::item* target, std::size_t min_distinct,
		                                              std::chrono::milliseconds timeout)
		{
			std::unique_lock<std::mutex> lock(mutex_);
			cv_.wait_for(lock, timeout, [&]() { return count_distinct_doubles_locked(target) >= min_distinct; });
			return updates_;
		}

	private:
		std::size_t count_distinct_doubles_locked(opc::item* target) const
		{
			std::vector<double> seen;
			for (const auto& entry : updates_)
			{
				if (entry.item_ptr != target || entry.data.value.vt != VT_R8)
				{
					continue;
				}
				const double val = entry.data.value.dblVal;
				bool duplicate = false;
				for (double prev : seen)
				{
					if (std::fabs(prev - val) < 1e-9)
					{
						duplicate = true;
						break;
					}
				}
				if (!duplicate)
				{
					seen.push_back(val);
				}
			}
			return seen.size();
		}

		mutable std::mutex mutex_;
		std::condition_variable cv_;
		std::vector<Update> updates_;
	};

	// LightOPC populates its simulated cache on a 10 ms background tick.
	// Wait briefly if a brand-new server process has not completed its first tick yet.
	void read_until_good_cache(opc::item* it, opc::item::data& out, std::chrono::milliseconds timeout)
	{
		const auto deadline = std::chrono::steady_clock::now() + timeout;
		for (;;)
		{
			it->read(out, OPC_DS_CACHE);
			if (out.quality == OPC_QUALITY_GOOD && out.value.vt != VT_EMPTY)
			{
				return;
			}
			if (std::chrono::steady_clock::now() >= deadline)
			{
				return;
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(20));
		}
	}
} // namespace

TEST(LiveOpcServerTest, ConnectsAndReadsServerStatus)
{
	const std::wstring prog_id = get_test_prog_id();

	auto host = opc::make_local_host();
	ASSERT_NE(host, nullptr);

	auto server = host->connect(prog_id.c_str(), opc::DA_20);
	ASSERT_NE(server, nullptr);

	opc::da_server::status status{};
	ASSERT_NO_THROW(server->get_status(status));

	EXPECT_EQ(status.server_state, OPC_STATUS_RUNNING);
	EXPECT_EQ(status.major_version, 3);
	EXPECT_EQ(status.minor_version, 2);
	EXPECT_EQ(status.build_number, 1);
	EXPECT_STREQ(status.vendor_info, L"Sample OPC Server #9");
	EXPECT_EQ(status.group_count, 0U);

	{
		auto grp = server->add_group(L"StatusCheckGroup", true, 100, 0.0f);
		ASSERT_NE(grp, nullptr);

		opc::da_server::status with_group{};
		ASSERT_NO_THROW(server->get_status(with_group));
		EXPECT_EQ(with_group.group_count, 1U);
	}

	opc::da_server::status after_remove{};
	ASSERT_NO_THROW(server->get_status(after_remove));
	EXPECT_EQ(after_remove.group_count, 0U);
}

TEST(LiveOpcServerTest, ReadsScalarStringAndArrayTagsFromCache)
{
	const std::wstring prog_id = get_test_prog_id();

	auto host = opc::make_host(L"localhost");
	ASSERT_NE(host, nullptr);

	auto server = host->connect(prog_id.c_str(), opc::DA_20);
	ASSERT_NE(server, nullptr);

	auto grp = server->add_group(L"CacheReadGroup", true, 50, 0.0f);
	ASSERT_NE(grp, nullptr);

	std::shared_ptr<opc::item> zuzu = grp->add_item(L"zuzu", true);
	std::shared_ptr<opc::item> lulu = grp->add_item(L"lulu", true);
	std::shared_ptr<opc::item> quiet = grp->add_item(L"quiet", true);
	std::shared_ptr<opc::item> text = grp->add_item(L"string", true);
	std::shared_ptr<opc::item> arr = grp->add_item(L"array", true);
	std::shared_ptr<opc::item> nested = grp->add_item(L"Tree/qw/qq", true);

	ASSERT_NE(zuzu, nullptr);
	ASSERT_NE(lulu, nullptr);
	ASSERT_NE(quiet, nullptr);
	ASSERT_NE(text, nullptr);
	ASSERT_NE(arr, nullptr);
	ASSERT_NE(nested, nullptr);

	opc::item::data zuzu_data;
	ASSERT_NO_THROW(read_until_good_cache(zuzu.get(), zuzu_data, std::chrono::seconds(2)));
	EXPECT_EQ(zuzu_data.value.vt, VT_R8);
	EXPECT_EQ(zuzu_data.quality, OPC_QUALITY_GOOD);
	EXPECT_TRUE(zuzu_data.timestamp.dwHighDateTime != 0 || zuzu_data.timestamp.dwLowDateTime != 0);

	opc::item::data lulu_data;
	ASSERT_NO_THROW(lulu->read(lulu_data, OPC_DS_CACHE));
	EXPECT_EQ(lulu_data.value.vt, VT_I2);
	EXPECT_EQ(lulu_data.value.iVal, 78);
	EXPECT_EQ(lulu_data.quality, OPC_QUALITY_GOOD);

	opc::item::data quiet_data;
	ASSERT_NO_THROW(quiet->read(quiet_data, OPC_DS_CACHE));
	EXPECT_EQ(quiet_data.value.vt, VT_I2);
	EXPECT_EQ(quiet_data.value.iVal, 1412);
	EXPECT_EQ(quiet_data.quality, OPC_QUALITY_LAST_KNOWN);

	opc::item::data string_data;
	ASSERT_NO_THROW(text->read(string_data, OPC_DS_CACHE));
	ASSERT_EQ(string_data.value.vt, VT_BSTR);
	ASSERT_NE(string_data.value.bstrVal, nullptr);
	EXPECT_GT(::SysStringLen(string_data.value.bstrVal), 0U);
	EXPECT_EQ(string_data.quality, OPC_QUALITY_GOOD);

	// Verify deep copy and move preserve real marshaled BSTR payloads.
	opc::item::data string_copy(string_data);
	ASSERT_EQ(string_copy.value.vt, VT_BSTR);
	EXPECT_STREQ(string_copy.value.bstrVal, string_data.value.bstrVal);
	opc::item::data string_moved(std::move(string_copy));
	ASSERT_EQ(string_moved.value.vt, VT_BSTR);
	EXPECT_STREQ(string_moved.value.bstrVal, string_data.value.bstrVal);

	opc::item::data array_data;
	ASSERT_NO_THROW(arr->read(array_data, OPC_DS_CACHE));
	ASSERT_EQ(array_data.value.vt, static_cast<VARTYPE>(VT_ARRAY | VT_I4));
	ASSERT_NE(array_data.value.parray, nullptr);
	EXPECT_EQ(array_data.quality, OPC_QUALITY_GOOD);
	EXPECT_EQ(::SafeArrayGetDim(array_data.value.parray), 1U);

	LONG lbound = 0;
	LONG ubound = -1;
	ASSERT_EQ(::SafeArrayGetLBound(array_data.value.parray, 1, &lbound), S_OK);
	ASSERT_EQ(::SafeArrayGetUBound(array_data.value.parray, 1, &ubound), S_OK);
	EXPECT_EQ(lbound, 0);
	EXPECT_EQ(ubound, 1);

	LONG elem0 = 0;
	ASSERT_EQ(::SafeArrayGetElement(array_data.value.parray, &lbound, &elem0), S_OK);
	EXPECT_EQ(elem0, 333);

	// Verify deep copy preserves real marshaled SAFEARRAY payloads.
	opc::item::data array_copy(array_data);
	ASSERT_EQ(array_copy.value.vt, static_cast<VARTYPE>(VT_ARRAY | VT_I4));
	LONG copy_elem0 = 0;
	ASSERT_EQ(::SafeArrayGetElement(array_copy.value.parray, &lbound, &copy_elem0), S_OK);
	EXPECT_EQ(copy_elem0, 333);

	opc::item::data nested_data;
	ASSERT_NO_THROW(nested->read(nested_data, OPC_DS_CACHE));
}

TEST(LiveOpcServerTest, ReceivesOutOfProcessDataChangeCallbacks)
{
	const std::wstring prog_id = get_test_prog_id();

	auto host = opc::make_host(L"127.0.0.1");
	ASSERT_NE(host, nullptr);

	auto server = host->connect(prog_id.c_str(), opc::DA_20);
	ASSERT_NE(server, nullptr);

	auto grp = server->add_group(L"CallbackGroup", true, 50, 0.0f);
	ASSERT_NE(grp, nullptr);

	std::shared_ptr<opc::item> zuzu = grp->add_item(L"zuzu", true);
	ASSERT_NE(zuzu, nullptr);

	LiveDataChangedSink sink;
	ASSERT_NO_THROW(grp->enable_callback(&sink));

	const auto updates = sink.wait_for_distinct_doubles(zuzu.get(), 3, std::chrono::seconds(5));

	ASSERT_NO_THROW(grp->disable_callback());

	std::vector<double> values;
	for (const auto& entry : updates)
	{
		EXPECT_EQ(entry.item_ptr, zuzu.get());
		ASSERT_EQ(entry.data.value.vt, VT_R8);
		EXPECT_EQ(entry.data.quality, OPC_QUALITY_GOOD);
		EXPECT_TRUE(entry.data.timestamp.dwHighDateTime != 0 || entry.data.timestamp.dwLowDateTime != 0);
		if (values.empty() || std::fabs(values.back() - entry.data.value.dblVal) >= 1e-9)
		{
			values.push_back(entry.data.value.dblVal);
		}
	}

	ASSERT_GE(values.size(), 3U);
	EXPECT_GT(values.back(), values.front());
}

TEST(LiveOpcServerTest, HandlesErrorsAndMismatchedDaVersion)
{
	const std::wstring prog_id = get_test_prog_id();

	auto host = opc::make_local_host();
	ASSERT_NE(host, nullptr);

	// LightOPC registers OPC DA 1.0 and 2.0 categories only, not 3.0.
	try
	{
		(void)host->connect(prog_id.c_str(), opc::DA_30);
		FAIL() << "Expected opc::opc_exception when connecting to DA 2.0 server with DA_30";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), REGDB_E_CLASSNOTREG);
	}

	try
	{
		(void)host->connect(L"LibOpc.NonExistent.Server.1", opc::DA_20);
		FAIL() << "Expected opc::opc_exception for unknown ProgID";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), REGDB_E_CLASSNOTREG);
	}

	auto server = host->connect(prog_id.c_str(), opc::DA_20);
	ASSERT_NE(server, nullptr);

	auto grp = server->add_group(L"ErrorGroup", true, 100, 0.0f);
	ASSERT_NE(grp, nullptr);

	// LightOPC defines "wr-only" with OPC_WRITEABLE access rights only.
	std::shared_ptr<opc::item> write_only = grp->add_item(L"wr-only", true);
	ASSERT_NE(write_only, nullptr);

	opc::item::data out;
	try
	{
		write_only->read(out, OPC_DS_CACHE);
		FAIL() << "Expected opc::opc_exception when reading write-only tag";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_TRUE(FAILED(ex.error_code()));
	}
}

TEST(LiveOpcServerTest, SharedItemSurvivesParentGroupDestruction)
{
	const std::wstring prog_id = get_test_prog_id();

	auto host = opc::make_local_host();
	ASSERT_NE(host, nullptr);

	auto server = host->connect(prog_id.c_str(), opc::DA_20);
	ASSERT_NE(server, nullptr);

	std::shared_ptr<opc::item> lulu;
	{
		auto grp = server->add_group(L"TransientLiveGroup", true, 50, 0.0f);
		ASSERT_NE(grp, nullptr);

		lulu = grp->add_item(L"lulu", true);
		ASSERT_NE(lulu, nullptr);
		EXPECT_EQ(lulu.use_count(), 2);

		opc::item::data live_data;
		ASSERT_NO_THROW(read_until_good_cache(lulu.get(), live_data, std::chrono::seconds(2)));
		EXPECT_EQ(live_data.value.vt, VT_I2);
		EXPECT_EQ(live_data.value.iVal, 78);
	}

	// Verify LightOPC removed the server-side group.
	opc::da_server::status status{};
	ASSERT_NO_THROW(server->get_status(status));
	EXPECT_EQ(status.group_count, 0U);

	// The retained shared_ptr<item> remains safe to inspect (no dangling group&),
	// and reading against the removed group fails cleanly with a COM error.
	EXPECT_EQ(lulu.use_count(), 1);
	EXPECT_STREQ(lulu->name(), L"lulu");

	opc::item::data stale_data;
	try
	{
		lulu->read(stale_data, OPC_DS_CACHE);
		FAIL() << "Expected opc::opc_exception after parent group destruction";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_TRUE(FAILED(ex.error_code()));
	}
}
