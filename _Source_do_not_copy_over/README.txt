SSV CHECKLISTS 1.2 - SOURCE CODE
================================

Modules\SSV_OV.dll in this add-on was built from:

  Space Shuttle Vessel source, tag v1.17
  https://github.com/GLS-SSV/SSV/tree/v1.17

with the files in this folder added or replaced (same paths as in
the SSV repository):

  Orbitersdk\Space Shuttle Vessel\OV\checklist\         (new)
      ChecklistController.h/.cpp, checklistControllerHelpers.cpp,
      ChecklistConnector.h/.cpp, ChecklistMFD.h/.cpp,
      BasicExcelVC6.hpp/.cpp
  Orbitersdk\Space Shuttle Vessel\OV\Atlantis.h/.cpp     (checklist hooks)
  Orbitersdk\Space Shuttle Vessel\OV\vc\BasicSwitch.h,
      BasicRotarySwitch.h                                 (position accessors)
  Orbitersdk\Space Shuttle Vessel\OV\vc\CircuitBreaker.h,
      SelectorWheel.h                                     (mesh group accessors, for FLSH)
  Orbitersdk\Space Shuttle Vessel\SSVlib\include\PanelGroup.h (component lookup)
  Orbitersdk\Space Shuttle Vessel\OV\SSV_OV_2017.vcxproj(.filters)
      (adds the new files; set the Windows SDK version to one you have)

Build: Visual Studio 2022 with the v141 toolset and C++ ATL for v141,
SSV_OV project, Release | Win32, inside an Orbiter 2024 (32-bit)
folder with SSV 1.17 installed.

The checklist controller, MFD and BasicExcel reader are ported from
Project Apollo - NASSP (https://github.com/orbiternassp/NASSP).
BasicExcel has one SSV fix (DBCELL records), marked "SSV:".

Licence: GNU General Public License, version 2 or later, as SSV
and NASSP.
