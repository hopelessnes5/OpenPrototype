@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1

set "TESTS_DIR=%~dp0"
set "OUT_DIR=%TESTS_DIR%..\..\analysis\ghidra\temp"
if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"

for %%T in (light_collection light_fields light_selection light_sort_equivalence vertex_lights camera_view d3d9_viewport_path visibility_frustum collect_lights spot_cone light_frame_driver pddi_light_batch light_animation light_loader light_blend_controller inventory_texture userdata_assignment pddi_light_upload shader_light_constants shader_spot_tail spot_shader_angles shader_matrix_build light_ctor light_decay_copy opaque_pointer_replace light_classification view_record_consumer view_slot_release_call float4_copy shadow_state light_default_ctor view_task_setup view_task_packet) do (
    cl /nologo /EHsc /W3 /Fe:"%OUT_DIR%\%%T_test.exe" "%TESTS_DIR%%%T_test.cpp" || exit /b 1
    "%OUT_DIR%\%%T_test.exe" || exit /b 1
    echo %%T_test: PASS
)
cl /nologo /EHsc /W3 /Fe:"%OUT_DIR%\startup_test.exe" "%TESTS_DIR%..\..\exe\tests\startup_test.cpp" || exit /b 1
"%OUT_DIR%\startup_test.exe" || exit /b 1
echo startup_test: PASS
cl /nologo /EHsc /W3 /Fe:"%OUT_DIR%\sdk_pattern_scan_test.exe" "%TESTS_DIR%..\..\..\sdk\tests\pattern_scan_test.cpp" || exit /b 1
"%OUT_DIR%\sdk_pattern_scan_test.exe" || exit /b 1
echo sdk_pattern_scan_test: PASS
echo COMPLETE: all model tests passed
endlocal
