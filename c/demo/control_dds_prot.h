#ifndef CONTROL_DDS_PROT_H
#define CONTROL_DDS_PROT_H

#include "../idl/idl_common.h"
#include "../idl/idl_robot_control.h"

int control_dds_init(void);
void control_dds_write_control_test(void);
void control_dds_write_debug_test(void);
void control_dds_read_control(void);
void control_dds_read_control_cdr(void);
#endif // CONTROL_DDS_PROT_H