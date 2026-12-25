# La alimentación de siempre de LibreLane, y la de las memorias: sus tiras van en Metal4, hacia arriba, y las de arriba
# del chip en TopMetal1, también hacia arriba. Las juntan tiras de Metal5, atravesadas
source $::env(SCRIPTS_DIR)/openroad/common/pdn_cfg.tcl
add_pdn_stripe -grid macro -layer Metal5 -width 2.81 -pitch 11.24 -offset 2.81 -spacing 2.81 -nets "VSS VDD" -starts_with POWER
add_pdn_connect -grid macro -layers "Metal4 Metal5"
add_pdn_connect -grid macro -layers "Metal5 TopMetal1"
