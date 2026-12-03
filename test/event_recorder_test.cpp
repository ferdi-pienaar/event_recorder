/*
 */
#include <iostream>
#include "record_table.h"
#include "record_table_iterator.h"
#include "record_table_manager.h"
#include "gtest/gtest.h"
#include <vector>

using namespace Event_record;

// A 'dumper' functor that lets test check what code-under-test dumps.
template <typename ENTRY>
struct Dump_spy
{
    // Save 'dumped' entries so we can examine them later.
    void operator()(const ENTRY & i)
    {
        store.push_back(i);
    }

    std::vector<ENTRY> store;
};

// Helper function: return a lambda that returns true if sub_string appears in table_name.
std::function<bool(const std::string &)> get_substring_matcher(const std::string &sub_string)
{
    auto matcher = [&](std::string table_name)
    {
        auto pos = table_name.find(sub_string);
        return pos != std::string::npos;
    };
    return matcher;
}

class Record_table_default_config_test : public testing::Test
{
protected:
   Record_table_default_config_test() : pcfg(cfg) {}

   Table_init_config cfg;
   Table_config pcfg;
};

TEST_F(Record_table_default_config_test, default_members)
{
    EXPECT_EQ(0, pcfg.get_size());
    EXPECT_FALSE(pcfg.get_enabled());
}

// Don't use input config if enabled but size=0.
TEST_F(Record_table_default_config_test, init_enabled_size_0)
{
    cfg.enable();
    Table_config pvt_cfg(cfg);
    EXPECT_FALSE(pvt_cfg.get_enabled());
}

class Record_table_initialized_config_test : public testing::Test
{
protected:
   Record_table_initialized_config_test() : pcfg(cfg) {}

   Table_init_config cfg = Table_init_config().oneshot().size(14).enable();
   Table_config pcfg;
};

TEST_F(Record_table_initialized_config_test, verify_params)
{
    EXPECT_EQ(14, pcfg.get_size());
    EXPECT_TRUE(pcfg.get_enabled());
    EXPECT_TRUE(pcfg.get_oneshot());
}

class Record_table_test : public testing::Test
{
protected:
};

TEST_F(Record_table_test, table_enabled)
{
    Table<int> rtable(Table_init_config().size(12).enable());

    EXPECT_TRUE(rtable.enabled());
}

// Can't modify size of an enabled table.
TEST_F(Record_table_test, set_size_enabled)
{
    Table<int> rtable(Table_init_config().size(1).enable());

    EXPECT_EQ(rtable.set_size(2), Table_op_itf::Result::FAIL_WHILE_ENABLED);
}

// Can't modify oneshot/rollover of an enabled table.
TEST_F(Record_table_test, set_oneshot_enabled)
{
    Table<int> rtable(Table_init_config().size(1).enable());

    EXPECT_EQ(rtable.oneshot(true), Table_op_itf::Result::FAIL_WHILE_ENABLED);
}

// Can't dump if no dump callback is registered.
TEST_F(Record_table_test, dump_no_callback)
{
    Table<int> rtable(Table_init_config().size(1));

    EXPECT_EQ(rtable.dump(), Table_op_itf::Result::FAIL_CALLBACK_NOT_REGISTERED);
}

// Can't dump_state if no dump_state callback is registered.
TEST_F(Record_table_test, dump_state_no_callback)
{
    Table<int> rtable(Table_init_config().size(1));

    EXPECT_EQ(rtable.dump_state(), Table_op_itf::Result::FAIL_CALLBACK_NOT_REGISTERED);
}

TEST_F(Record_table_test, table_enable_empty_fail)
{
    Table<int> rtable;

    EXPECT_EQ(rtable.enable(true), Table_op_itf::Result::FAIL_WHILE_SIZE_0);
}

TEST_F(Record_table_test, table_enable)
{
    Table<int> rtable(Table_init_config().size(12));

    EXPECT_FALSE(rtable.enabled());
    EXPECT_EQ(rtable.enable(true), Table_op_itf::Result::OK);
    EXPECT_TRUE(rtable.enabled());
}

TEST_F(Record_table_test, table_resize_and_enable)
{
    Table<int> rtable;

    EXPECT_EQ(rtable.set_size(6), Table_op_itf::Result::OK);
    EXPECT_EQ(rtable.enable(true), Table_op_itf::Result::OK);
    EXPECT_TRUE(rtable.enabled());
}

TEST_F(Record_table_test, write_1_entry)
{
    Table<int> rtable(Table_init_config().size(12).enable());

    rtable.get_write_entry() = 13;

    EXPECT_EQ(1, rtable.get_num_written_entries());
}

class Record_tableRollover_test : public testing::Test
{
protected:
    Record_tableRollover_test() : rtable(Table_init_config().size(1), std::ref(dump_spy)) {}

    TableRollover<int> rtable;
    Dump_spy<int> dump_spy;
};

// A table that's hardcoded rollover refuses command to become oneshot.
TEST_F(Record_tableRollover_test, set_oneshot_fail)
{
    EXPECT_EQ(rtable.oneshot(true), Table_op_itf::Result::FAIL_RUNTIME_CHANGE);
    EXPECT_FALSE(rtable.oneshot());
}

// Rollover, so new entries overwrite old ones.
TEST_F(Record_tableRollover_test, rollover)
{
    rtable.enable(true);
    rtable.get_write_entry() = 1;
    rtable.get_write_entry() = 2;
    rtable.dump();

    // The sole entry is the last one written.
    ASSERT_EQ(1, dump_spy.store.size());
    EXPECT_EQ(2, dump_spy.store.front());
}

class Record_tableOneshot_test : public testing::Test
{
protected:
    Record_tableOneshot_test() : rtable(Table_init_config().size(1), std::ref(dump_spy)) {}

    TableOneshot<int> rtable;
    Dump_spy<int> dump_spy;
};

// A table that's hardcoded oneshot refuses command to become rollover.
TEST_F(Record_tableOneshot_test, set_rollover_fail)
{
    EXPECT_EQ(rtable.oneshot(false), Table_op_itf::Result::FAIL_RUNTIME_CHANGE);
    EXPECT_TRUE(rtable.oneshot());
}

// Oneshot, so writing stops when table is full.
TEST_F(Record_tableOneshot_test, oneshot)
{
    rtable.enable(true);
    rtable.get_write_entry() = 1;
    EXPECT_TRUE(rtable.is_stopped());
    rtable.get_write_entry() = 2;
    rtable.dump();

    // The sole entry is the first one written.
    ASSERT_EQ(1, dump_spy.store.size());
    EXPECT_EQ(1, dump_spy.store.front());
}

class Record_table_with_entries_test : public testing::Test
{
  protected:
    Record_table_with_entries_test()
        : itable(Table_init_config().size(12).enable(), std::ref(dump_spy)),
          table_iter(itable),
          empty_table(Table_init_config().size(12)),
          empty_table_iter(empty_table) {};

    virtual void SetUp()
    {
        itable.get_write_entry() = 5;
    }

    Dump_spy<int> dump_spy;
    Table<int> itable;
    Table_iterator<int> table_iter;
    Table<int> empty_table;
    Table_iterator<int> empty_table_iter;
};

TEST_F(Record_table_with_entries_test, iterator_first)
{
    table_iter.begin();
    EXPECT_FALSE(table_iter.end());
    EXPECT_EQ(5, table_iter.get_current());

    // After the single entry, reach the end.
    table_iter.next();
    EXPECT_TRUE(table_iter.end());
}

// Get write entry does not access a real entry because the table is disabled.
TEST_F(Record_table_with_entries_test, disabled_table_write)
{
    // Get write entry does not access an real entry because the table is disabled.
    empty_table.get_write_entry() = 13;

    empty_table_iter.begin();
    EXPECT_TRUE(empty_table_iter.end());
}

// Empty table is enabled, but still has no entries, so iterator ends.
TEST_F(Record_table_with_entries_test, iterator_no_writes)
{
    EXPECT_EQ(empty_table.enable(true), Table_op_itf::Result::OK);
    empty_table_iter.begin();
    EXPECT_TRUE(empty_table_iter.end());
}

TEST_F(Record_table_with_entries_test, clear)
{
    EXPECT_EQ(itable.enable(false), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.clear(), Table_op_itf::Result::OK);
    // Verify no entries after clear.
    table_iter.begin();
    EXPECT_TRUE(table_iter.end());
}

// No new entry created after stop().
TEST_F(Record_table_with_entries_test, stop)
{
    EXPECT_EQ(1, itable.get_num_written_entries());
    itable.stop();
    EXPECT_TRUE(itable.is_stopped());
    itable.get_write_entry() = 13;
    EXPECT_EQ(1, itable.get_num_written_entries());
}

TEST_F(Record_table_with_entries_test, iterator_next)
{
    itable.get_write_entry() = 13;

    table_iter.begin();
    EXPECT_FALSE(table_iter.end());
    EXPECT_EQ(5, table_iter.get_current());

    table_iter.next();
    EXPECT_FALSE(table_iter.end());
    EXPECT_EQ(13, table_iter.get_current());

    // After 2 written entries, reach the end.
    table_iter.next();
    EXPECT_TRUE(table_iter.end());
}

TEST_F(Record_table_with_entries_test, rollover)
{
    // Reduce size to trigger rollover.
    EXPECT_EQ(itable.enable(false), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.set_size(1), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.enable(true), Table_op_itf::Result::OK);

    itable.get_write_entry() = 25;
    itable.get_write_entry() = 29;
    
    EXPECT_EQ(itable.dump(), Table_op_itf::Result::OK);
    ASSERT_EQ(1, dump_spy.store.size());
    EXPECT_EQ(29, dump_spy.store[0]);
}

TEST_F(Record_table_with_entries_test, oneshot)
{
    EXPECT_EQ(itable.enable(false), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.set_size(2), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.oneshot(true), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.enable(true), Table_op_itf::Result::OK);

    itable.get_write_entry() = 13;
    EXPECT_TRUE(itable.active());
    itable.get_write_entry() = 14;
    EXPECT_FALSE(itable.active());
    itable.get_write_entry() = 15;

    // Only the first 2 entries are saved, because table is full.
    EXPECT_EQ(itable.dump(), Table_op_itf::Result::OK);
    ASSERT_EQ(2, dump_spy.store.size());
    EXPECT_EQ(13, dump_spy.store[0]);
    EXPECT_EQ(14, dump_spy.store[1]);
}

// After changing from oneshot to rollover, table records new entries.
TEST_F(Record_table_with_entries_test, oneshot_to_rollover)
{
    EXPECT_EQ(itable.enable(false), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.set_size(2), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.oneshot(true), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.enable(true), Table_op_itf::Result::OK);

    itable.get_write_entry() = 13;
    itable.get_write_entry() = 14;
    EXPECT_FALSE(itable.active()); // stopped.

    // Disable, change to rollover mode, and re-enable.
    EXPECT_EQ(itable.enable(false), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.oneshot(false), Table_op_itf::Result::OK);
    EXPECT_EQ(itable.enable(true), Table_op_itf::Result::OK);

    // Table is active and adds new entry.
    EXPECT_TRUE(itable.active()); // no longer stopped.
    itable.get_write_entry() = 15;

    // Only most recent entries are saved due to rollover.
    EXPECT_EQ(itable.dump(), Table_op_itf::Result::OK);
    ASSERT_EQ(2, dump_spy.store.size());
    EXPECT_EQ(14, dump_spy.store[0]);
    EXPECT_EQ(15, dump_spy.store[1]);
}

// A 'dumper' functor that lets test check what code-under-test dumps.
class Record_table_state_spy
{
public:
    // Save 'dumped' data so we can examine it later.
    void operator()(const Table_op_itf & table)
    {
        called = true;
        enabled = table.enabled();
        oneshot = table.oneshot();
        size = table.size();
        stopped = table.is_stopped();
    }

    bool called = false; // has this functor been called?
    bool enabled = false;
    bool oneshot = false;
    unsigned size = 0;
    bool stopped = false;
};

// A 'dumper' functor that lets test check what the manager outputs to operator.
struct Operator_spy
{
    // Save 'dumped' lines so we can examine them later.
    void operator()(const std::string &line)
    {
        lines.push_back(line);
    }

    std::vector<std::string> lines;
};

// A 'dumper' functor that lets test check what the manager outputs to operator.
struct Operator_result_spy
{
    // Save 'dumped' lines so we can examine them later.
    void operator()(Table_op_itf::Result result, const std::string &name)
    {
        results.emplace_back(result, name);
    }

    std::vector<std::pair<Table_op_itf::Result, std::string>> results;
};

// A manager with several tables, some of them enabled and with entries.
class Record_table_manager_test : public testing::Test
{
  protected:
    Record_table_manager_test()
        : itable(Table_init_config().size(12), std::ref(int_dump_spy)),
          ftable(Table_init_config().size(13).enable(), std::ref(float_dump_spy)),
          ftable2(Table_init_config().size(14).oneshot().enable(), std::ref(float_dump_spy2),
                  std::ref(state_spy)),
          ftable3(Table_init_config().size(15).oneshot().enable(), std::ref(float_dump_spy3)),
          mgr({{"int-table", itable},
               {"float-table", ftable},
               {"float-table2", ftable2},
               {"ftab3", ftable3}},
              std::ref(operator_result_spy),
              std::ref(operator_spy)) {};

    virtual void SetUp()
    {
        ftable.get_write_entry() = 2.5;
        ftable2.get_write_entry() = 3.5;
        ftable3.get_write_entry() = 5.5;
    }

    Record_table_state_spy state_spy;
    Dump_spy<int> int_dump_spy;
    Table<int> itable;
    Dump_spy<float> float_dump_spy;
    Table<float> ftable;
    Dump_spy<float> float_dump_spy2;
    Table<float> ftable2;
    Dump_spy<float> float_dump_spy3;
    Table<float> ftable3;
    Operator_spy operator_spy;
    Operator_result_spy operator_result_spy;
    Table_manager mgr;
};

// Verify disabled table is enabled by a call to its manager.
TEST_F(Record_table_manager_test, enable)
{
    EXPECT_TRUE(mgr.enable_tables(get_substring_matcher("int-tab"), true));
    EXPECT_TRUE(itable.enabled());
}

// Verify disabled table is set oneshot by a call to its manager.
TEST_F(Record_table_manager_test, oneshot)
{
    EXPECT_TRUE(mgr.oneshot_tables(get_substring_matcher("int-tab"), true));
    EXPECT_TRUE(itable.oneshot());
}

// Verify table size is changed by a call to its manager.
TEST_F(Record_table_manager_test, set_size)
{
    EXPECT_TRUE(mgr.size_tables(get_substring_matcher("int-tab"), 14));
    EXPECT_EQ(14, itable.size());
}

// Verify table entries are cleared by a call to its manager.
TEST_F(Record_table_manager_test, clear)
{
    EXPECT_EQ(1, ftable.get_num_written_entries());

    // Must disable the table for writing before we clear it.
    EXPECT_TRUE(mgr.enable_tables(get_substring_matcher("float-table"), false));
    EXPECT_TRUE(mgr.clear_tables(get_substring_matcher("float-table")));
    EXPECT_EQ(0, ftable.get_num_written_entries());
}

TEST_F(Record_table_manager_test, dump)
{
    EXPECT_TRUE(mgr.dump_tables(get_substring_matcher("table")));

    ASSERT_EQ(1, float_dump_spy.store.size());
    EXPECT_EQ(2.5, float_dump_spy.store.front());
}

// Manager dumps data from more than 1 table that it owns, but only for the tables that match the substring.
TEST_F(Record_table_manager_test, mgr_match2)
{
    EXPECT_TRUE(mgr.dump_tables(get_substring_matcher("table")));

    // Nothing dumped by this table because it is empty.
    EXPECT_EQ(0, int_dump_spy.store.size());

    ASSERT_EQ(1, float_dump_spy.store.size());
    EXPECT_EQ(2.5, float_dump_spy.store.front());

    ASSERT_EQ(1, float_dump_spy2.store.size());
    EXPECT_EQ(3.5, float_dump_spy2.store.front());

    // Nothing dumped by this table because its name does not match 'table' substring.
    EXPECT_EQ(0, float_dump_spy3.store.size());
}

// Verify that record table responds to its manager's dump_state request.
TEST_F(Record_table_manager_test, dump_state)
{
    EXPECT_TRUE(mgr.dump_tables_state(get_substring_matcher("float-table2")));

    ASSERT_TRUE(state_spy.called);
    EXPECT_TRUE(state_spy.enabled);
    EXPECT_TRUE(state_spy.oneshot);
    EXPECT_EQ(14, state_spy.size);
    EXPECT_FALSE(state_spy.stopped);
}

// Fail because some of the named tables don't have a registered dump-state callback.
TEST_F(Record_table_manager_test, dump_state_fail)
{
    EXPECT_FALSE(mgr.dump_tables_state(get_substring_matcher("tab")));

    ASSERT_EQ(operator_result_spy.results.size(), 4);
    EXPECT_EQ(operator_result_spy.results[0],
              std::make_pair(Table_op_itf::Result::FAIL_CALLBACK_NOT_REGISTERED,
                             std::string("float-table")));
    EXPECT_EQ(operator_result_spy.results[1],
              std::make_pair(Table_op_itf::Result::OK, std::string("float-table2")));
    EXPECT_EQ(operator_result_spy.results[2],
              std::make_pair(Table_op_itf::Result::FAIL_CALLBACK_NOT_REGISTERED,
                             std::string("ftab3")));
    EXPECT_EQ(operator_result_spy.results[3],
              std::make_pair(Table_op_itf::Result::FAIL_CALLBACK_NOT_REGISTERED,
                             std::string("int-table")));
}

// As a side-effect of doing other operation, mgr outputs the names of the tables that match sub-string
// and the results from the operation on each table.
TEST_F(Record_table_manager_test, names)
{
    EXPECT_TRUE(mgr.dump_tables(get_substring_matcher("f")));

    ASSERT_EQ(3, operator_spy.lines.size());
    EXPECT_EQ("float-table", operator_spy.lines[0]);
    EXPECT_EQ("float-table2", operator_spy.lines[1]);
    EXPECT_EQ("ftab3", operator_spy.lines[2]);

    ASSERT_EQ(3, operator_result_spy.results.size());
    EXPECT_EQ(std::make_pair(Table_op_itf::Result::OK, std::string("float-table")), operator_result_spy.results[0]);
    EXPECT_EQ(std::make_pair(Table_op_itf::Result::OK, std::string("float-table2")), operator_result_spy.results[1]);
    EXPECT_EQ(std::make_pair(Table_op_itf::Result::OK, std::string("ftab3")), operator_result_spy.results[2]);
}
