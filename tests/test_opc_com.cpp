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

#include <memory>
#include <string>
#include <type_traits>
#include <utility>

#include <atlbase.h>

#include <opc/opc_exception.hpp>
#include <opc/opc_group.hpp>
#include <opc/opc_host.hpp>
#include <opc/opc_item.hpp>
#include <opc/opc_server.hpp>
#include "mock_opc_server.hpp"
#include "opc_data_callback.hpp"
#include "opc_local_host.hpp"
#include "opc_remote_host.hpp"

namespace
{
	using test_support::MockConnectionPoint;
	using test_support::MockOpcServer;
	using test_support::RecordingDataChanged;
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

		std::shared_ptr<opc::item> it = grp->add_item(L"Random.Int4", true);
		ASSERT_NE(it, nullptr);
		EXPECT_STREQ(it->name(), L"Random.Int4");
		EXPECT_EQ(it->client(), static_cast<OPCHANDLE>(reinterpret_cast<intptr_t>(it.get())));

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
	std::shared_ptr<opc::item> it = grp->add_item(L"ValidItem", true);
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

	std::shared_ptr<opc::item> it = grp->add_item(L"Tag.Value", true);
	ASSERT_NE(it, nullptr);
	mock->last_group->next_read_value.vt = VT_I4;
	mock->last_group->next_read_value.lVal = 42;

	opc::item::data out;
	ASSERT_NO_THROW(it->read(out, OPC_DS_CACHE));
	EXPECT_EQ(out.value.lVal, 42);

	grp.reset();
	EXPECT_EQ(mock->remove_group_calls, 1);
}

TEST(GroupAndItemTest, ItemSurvivesParentGroupDestructionWithoutLeakingComGroup)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);

	bool group_destroyed = false;
	std::shared_ptr<opc::item> orphan_item;
	OPCHANDLE saved_client = 0;

	{
		std::unique_ptr<opc::group> grp = server.add_group(L"ShortLivedGroup", true, 100, 0.0f);
		ASSERT_NE(grp, nullptr);
		ASSERT_NE(mock->last_group, nullptr);
		mock->last_group->destroyed_flag = &group_destroyed;
		mock->last_group->next_read_value.vt = VT_I4;
		mock->last_group->next_read_value.lVal = 123;

		orphan_item = grp->add_item(L"Tag.Orphan", true);
		ASSERT_NE(orphan_item, nullptr);
		EXPECT_EQ(orphan_item.use_count(), 2);
		saved_client = orphan_item->client();

		opc::item::data value;
		ASSERT_NO_THROW(orphan_item->read(value, OPC_DS_CACHE));
		EXPECT_EQ(value.value.lVal, 123);
		EXPECT_EQ(mock->last_group->read_calls, 1);
	}

	// Parent group called RemoveGroup and dropped its item reference, while the retained
	// shared_ptr<item> keeps its own COM IOPCSyncIO reference until released.
	EXPECT_FALSE(group_destroyed);
	EXPECT_EQ(mock->remove_group_calls, 1);
	EXPECT_EQ(orphan_item.use_count(), 1);

	// Local metadata remains valid and safe to inspect (no dangling group&).
	EXPECT_STREQ(orphan_item->name(), L"Tag.Orphan");
	EXPECT_EQ(orphan_item->client(), saved_client);

	// Reading after parent group removal propagates the server's COM disconnect error cleanly.
	opc::item::data after_destroy;
	try
	{
		orphan_item->read(after_destroy, OPC_DS_CACHE);
		FAIL() << "Expected opc_exception after parent group destruction";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), RPC_E_DISCONNECTED);
	}

	// Releasing the last shared_ptr<item> releases the final COM reference with zero leaks.
	orphan_item.reset();
	EXPECT_TRUE(group_destroyed);
}

TEST(GroupAndItemTest, ItemSurvivesExplicitGroupRemoveAndRejectsSubsequentOps)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	std::unique_ptr<opc::group> grp = server.add_group(L"RemovedGroup", true, 100, 0.0f);
	ASSERT_NE(mock->last_group, nullptr);

	bool group_destroyed = false;
	mock->last_group->destroyed_flag = &group_destroyed;

	std::shared_ptr<opc::item> it = grp->add_item(L"Tag.BeforeRemove", true);
	ASSERT_NE(it, nullptr);

	grp->remove(false);
	EXPECT_FALSE(group_destroyed);
	EXPECT_EQ(mock->remove_group_calls, 1);
	EXPECT_EQ(mock->removed_group_force, FALSE);

	opc::item::data out;
	try
	{
		it->read(out, OPC_DS_CACHE);
		FAIL() << "Expected opc_exception after explicit group::remove()";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), RPC_E_DISCONNECTED);
	}

	try
	{
		(void)grp->add_item(L"Tag.AfterRemove", true);
		FAIL() << "Expected opc_exception when adding item to removed group";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), CO_E_OBJNOTCONNECTED);
	}

	RecordingDataChanged listener;
	try
	{
		grp->enable_callback(&listener);
		FAIL() << "Expected opc_exception when enabling callback on removed group";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), CO_E_OBJNOTCONNECTED);
	}

	grp.reset();
	EXPECT_FALSE(group_destroyed);
	it.reset();
	EXPECT_TRUE(group_destroyed);
}

TEST(GroupAndItemTest, ItemSurvivesGroupClearWhileParentGroupIsAlive)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	std::unique_ptr<opc::group> grp = server.add_group(L"ClearableGroup", true, 100, 0.0f);
	ASSERT_NE(mock->last_group, nullptr);

	bool group_destroyed = false;
	mock->last_group->destroyed_flag = &group_destroyed;
	mock->last_group->next_read_value.vt = VT_I4;
	mock->last_group->next_read_value.lVal = 55;

	std::shared_ptr<opc::item> kept = grp->add_item(L"Tag.Kept", true);
	std::weak_ptr<opc::item> dropped = grp->add_item(L"Tag.Dropped", true);
	EXPECT_EQ(kept.use_count(), 2);
	EXPECT_FALSE(dropped.expired());

	grp->clear();
	EXPECT_FALSE(group_destroyed);
	EXPECT_TRUE(dropped.expired());
	EXPECT_EQ(kept.use_count(), 1);

	opc::item::data value;
	ASSERT_NO_THROW(kept->read(value, OPC_DS_CACHE));
	EXPECT_EQ(value.value.lVal, 55);
}

TEST(GroupAndItemTest, ItemSurvivesDaServerThenGroupDestruction)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	auto server = std::make_unique<opc::da_server>(server_com);
	std::unique_ptr<opc::group> grp = server->add_group(L"MixedOrderGroup", true, 100, 0.0f);
	ASSERT_NE(mock->last_group, nullptr);

	bool group_destroyed = false;
	mock->last_group->destroyed_flag = &group_destroyed;
	mock->last_group->next_read_value.vt = VT_I4;
	mock->last_group->next_read_value.lVal = 88;

	std::shared_ptr<opc::item> it = grp->add_item(L"Tag.Mixed", true);

	server.reset();
	opc::item::data value;
	ASSERT_NO_THROW(it->read(value, OPC_DS_CACHE));
	EXPECT_EQ(value.value.lVal, 88);

	grp.reset();
	EXPECT_FALSE(group_destroyed);
	EXPECT_EQ(mock->remove_group_calls, 1);

	try
	{
		it->read(value, OPC_DS_CACHE);
		FAIL() << "Expected opc_exception after group destruction";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), RPC_E_DISCONNECTED);
	}

	it.reset();
	EXPECT_TRUE(group_destroyed);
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
	std::shared_ptr<opc::item> it = grp->add_item(L"Sensor.Temp", true);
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
	EXPECT_EQ(listener.last_item, it.get());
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

TEST(DataCallbackTest, DestructorStillRemovesGroupWhenUnadviseFails)
{
	ATL::CComPtr<IOPCServer> server_com;
	MockOpcServer* mock = new MockOpcServer();
	server_com.Attach(mock);

	opc::da_server server(server_com);
	std::unique_ptr<opc::group> grp = server.add_group(L"UnadviseFailGroup", true, 100, 0.0f);
	ASSERT_NE(mock->last_group, nullptr);

	bool group_destroyed = false;
	mock->last_group->destroyed_flag = &group_destroyed;
	MockConnectionPoint* cp = mock->last_group->connection_point();
	ATL::CComPtr<IConnectionPoint> keep_cp_alive(cp);

	std::shared_ptr<opc::item> it = grp->add_item(L"Sensor.FailUnadvise", true);
	RecordingDataChanged listener;
	ASSERT_NO_THROW(grp->enable_callback(&listener));

	cp->unadvise_hr = E_FAIL;
	ASSERT_NO_THROW(grp.reset());

	EXPECT_FALSE(group_destroyed);
	EXPECT_EQ(mock->remove_group_calls, 1);

	opc::item::data out;
	try
	{
		it->read(out, OPC_DS_CACHE);
		FAIL() << "Expected opc_exception after group destruction";
	}
	catch (const opc::opc_exception& ex)
	{
		EXPECT_EQ(ex.error_code(), RPC_E_DISCONNECTED);
	}

	it.reset();
	EXPECT_TRUE(group_destroyed);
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
