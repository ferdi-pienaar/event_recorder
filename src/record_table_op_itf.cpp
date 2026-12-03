#include "record_table_op_itf.h"

namespace Event_record
{

std::map<Table_op_itf::Result, const char *> Table_op_itf::m_result_msg =
{
    {Table_op_itf::Result::OK, nullptr},
    {Table_op_itf::Result::FAIL_WHILE_SIZE_0, "not supported with size 0"},
    {Table_op_itf::Result::FAIL_RUNTIME_CHANGE, "change at run-time not supported"},
    {Table_op_itf::Result::FAIL_WHILE_ENABLED, "change while enabled not supported"},
    {Table_op_itf::Result::FAIL_CALLBACK_NOT_REGISTERED, "callback for this operation is not registered"}
};

} // namespace Event_record
