;===== CC2_START_GCODE ================
;===== date: 2026-01-16-001 =====================

G90
M104 S140
M140 S[bed_temperature_initial_layer_single]
M190 S[bed_temperature_initial_layer_single] A
{if filament_type[initial_no_support_extruder]=="ASA" || filament_type[initial_no_support_extruder]=="ABS"}
M106 P3 S0 ; Gehäuselüfter aus, die Wärme bleibt im Raum
G4 S600 ; ASA/ABS: Raum 10 min aufwärmen, erst danach das Bett vermessen
{endif}
M106 S0
BED_MESH_CALIBRATE mesh_min={adaptive_bed_mesh_min[0]},{adaptive_bed_mesh_min[1]} mesh_max={adaptive_bed_mesh_max[0]},{adaptive_bed_mesh_max[1]} ALGORITHM=[bed_mesh_algo] PROBE_COUNT={bed_mesh_probe_count[0]},{bed_mesh_probe_count[1]} ADAPTIVE=0 ADAPTIVE_MARGIN=0 FROM_SLICER=1
M204 S{min(20000,max(1000,outer_wall_acceleration))} ;Call exterior wall print acceleration
G28
M109 S[nozzle_temperature_initial_layer]
M6211 A1 L200 T[initial_no_support_extruder] Q[nozzle_temperature_initial_layer] R[nozzle_temperature_initial_layer] S[nozzle_temperature_initial_layer]
T[initial_no_support_extruder]

{if first_layer_print_min[1] > 0.5}
G180 S7
G1 X{print_bed_max[0]*0.5-1} Y-1.2 F20000
G1 Z0.5 F900
M109 S[nozzle_temperature_initial_layer]
M83
G92 E0 ;Reset Extruder
G1 E6 F{min(1200, max(120, filament_max_volumetric_speed[initial_no_support_extruder]*60/2/2.5043))} 
M106 S200
G1 X{print_bed_max[0]*0.5-41} E20 F{min(12000, max(1200, filament_max_volumetric_speed[initial_no_support_extruder]*60/2/2.5043))} 
G1 F6000
G1 X{print_bed_max[0]*0.5-46} E0.8
{else}
G1 E30 F{min(1200, max(120, filament_max_volumetric_speed[initial_no_support_extruder]*60/2/2.5043))}
{endif}
M106 S0
G180 S8
G1 F20000
G92 E0 ;Reset Extruder
SET_PRINT_STATS_INFO TOTAL_LAYER=[total_layer_count] CURRENT_LAYER=0
;LAYER_COUNT:[total_layer_count]
;LAYER:0