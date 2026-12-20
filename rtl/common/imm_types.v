// -----------------------------------------------------------------------------
// imm_types.v: qué inmediato arma imm_gen.
// -----------------------------------------------------------------------------
`ifndef MISIRI_IMM_TYPES_V
`define MISIRI_IMM_TYPES_V

`define IMM_I 3'd0
`define IMM_B 3'd1
`define IMM_U 3'd2
`define IMM_J 3'd3
`define IMM_Z 3'd4   // El de CSRRWI, CSRRSI y CSRRCI: 5 bits sin signo

`endif
