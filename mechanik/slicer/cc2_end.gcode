;===== CC2_END_GCODE ================
;===== date: 2026-01-16-001 =====================


M140 S0 ;Turn-off bed
M83
G92 E0 ; zero the extruder
G1 E-1.5 F1800
G2 I0 J1 Z{max_layer_z+0.5} F3000 ; lower z a little
M106 S0
M106 P2 S0
G90
{if max_layer_z > 75}G1 Z{min(max_layer_z+5, printable_height+0.5)} F20000{else}G1 Z80 F20000 {endif}; Move print head up 
G180 S9
M104 S0
{if filament_type[initial_no_support_extruder]=="ASA" || filament_type[initial_no_support_extruder]=="ABS"}
G4 S600 ; ASA/ABS: 10 min bei geschlossener Haube langsam abkühlen
M106 P3 S255 ; Gehäuselüfter voll: Luft durch den Aktivkohlefilter
G4 S600 ; 10 min filtern
M106 P3 S0
{endif}
M84
