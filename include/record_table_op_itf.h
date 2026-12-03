/*
 * The client uses this abstract operator interface to dump Event_record::Table contents and state
 * using callback functions that the client registers when it creates the tables. The client can
 * also modify Table config. The following operations clear the table: clear, set_size.
 */
#pragma once
#include <map>

namespace Event_record
{

// Operator's interface to Table.
// xxx noexcept everywhere?

class Table_op_itf
{
public:
    enum class Result
    {
        OK,
        FAIL_WHILE_SIZE_0,
        FAIL_RUNTIME_CHANGE,
        FAIL_WHILE_ENABLED,
        FAIL_CALLBACK_NOT_REGISTERED
    };

    static std::map<Result, const char *> m_result_msg;

    virtual Result set_size(unsigned) noexcept = 0;
    virtual Result enable(bool) noexcept = 0;
    virtual Result oneshot(bool) noexcept = 0;
    virtual Result clear() noexcept = 0;
    // Call the registered dump callback for each written entry.
    virtual Result dump() const = 0;
    virtual Result dump_state() const = 0;
    virtual unsigned size() const noexcept = 0;
    virtual bool enabled() const noexcept = 0;
    virtual bool oneshot() const noexcept = 0;
    virtual bool active() const noexcept = 0;
    virtual bool is_stopped() const noexcept = 0;
    virtual unsigned get_num_written_entries() const noexcept = 0;
};

} // namespace Event_record
