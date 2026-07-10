# VxWorks 7 app component. Add this directory to a VIP (VxWorks Image
# Project) to link ursim_controller into the kernel image.
# See docs/BUILD.md.

project(ursim_controller)

vx_add_module(
    TYPE            component
    LIB_TYPE        SYSTEM_KERNEL
)

vx_add_source(
    FILES
        ur_dashboard.c
        ur_secondary.c
        ur_rtde.c
        ursim_controller.c
)

vx_add_include_path(
    DIRS include
)

vx_add_component(
    INCLUDE_URSIM_CONTROLLER
)

vx_add_parameter(
    PARAMS
        INCLUDE_URSIM_CONTROLLER
)

vx_add_prj_config_file()
