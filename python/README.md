# mbus Python Package

This directory builds the Python wheel for mbus.

Single source entry:

- All Python package code lives under mbus/
- Development imports must use mbus.wrapper and mbus.idl.*
- Generated Python IDL code must be written into mbus/idl/

Public imports:

- from mbus.wrapper import MbusNode
- from mbus.idl.Common import AttitudeAngles
- from mbus.idl.RobotControl import Control

The wheel only includes the mbus package. Demo sources are kept in the repository and are not packaged.