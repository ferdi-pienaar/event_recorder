/*
 * This module depends only on the operator interface of Event_record::Table.
 */
#include "record_table_manager.h"
#include "record_table_op_itf.h"
#include <sstream>

namespace Event_record
{

Table_manager::Table_manager(const std::map<std::string, Table_op_itf &> &tables,
                             OPERATOR_RESULT_CALLBACK op_res,
                             OPERATOR_OUTPUT_CALLBACK op_out)
    : m_tables(tables), m_operator_result(op_res), m_operator_out(op_out)
{
}

// xxx should tables be disabled?
// It seems useful since we don't know what may be most convenient for client operator...
bool Table_manager::dump_tables(const std::function<bool(const std::string &)> &name_matcher) const
{
    return do_tables(name_matcher, [](Table_op_itf &t) { return t.dump(); });
}

bool Table_manager::enable_tables(const std::function<bool(const std::string &)> &name_matcher,
                                  bool enable) const
{
    return do_tables(name_matcher, [&](Table_op_itf &t) { return t.enable(enable); });
}

bool Table_manager::oneshot_tables(const std::function<bool(const std::string &)> &name_matcher,
                                   bool one) const
{
    return do_tables(name_matcher, [&](Table_op_itf &t) { return t.oneshot(one); });
}

bool Table_manager::size_tables(const std::function<bool(const std::string &)> &name_matcher,
                                unsigned size) const
{
    return do_tables(name_matcher, [&](Table_op_itf &t) { return t.set_size(size); });
}

bool Table_manager::clear_tables(const std::function<bool(const std::string &)> &name_matcher) const
{
    return do_tables(name_matcher, [](Table_op_itf &t) { return t.clear(); });
}

bool Table_manager::dump_tables_state(
    const std::function<bool(const std::string &)> &name_matcher) const
{
    return do_tables(name_matcher, [](Table_op_itf &t) { return t.dump_state(); });
}

// Call table_fn for all tables in this manager that have names that return true from matcher.
bool Table_manager::do_tables(const std::function<bool(const std::string &)> &name_matcher,
                              const std::function<Table_op_itf::Result(Table_op_itf &)> &table_fn) const
{
    // Lambda returns true iff the user-provided name_matcher matches the Table's name.
    auto matcher = [&](const std::pair<std::string, Table_op_itf &> &item)
    { return name_matcher(item.first); };

    bool result = true; // Success, unless something fails below.
    for (auto iter = m_tables.begin();; ++iter)
    {
        // Search remaining items in map for a matching name.
        iter = std::find_if(iter, m_tables.end(), matcher);
        if (iter == m_tables.end())
        {
            // Done: no (more) matching tables.
            break;
        }

        // Found a matching table: output its name so operator knows this table matched their input.
        auto &[name, table] = *iter;

        if (m_operator_out != nullptr)
        {
            m_operator_out(name);
        }

        Table_op_itf::Result table_result = table_fn(table);
        // Pass result to operator.
        if (m_operator_result != nullptr)
        {
            m_operator_result(table_result, name);
        }

        if (table_result != Table_op_itf::Result::OK)
        {
            result = false;
        }
    }
    return result;
}


} // namespace Event_record
