# -----------------------------------------------------------------------------
# relleno.py: el relleno de activa, poly y metal que pide el proceso, con los guiones del PDK de IHP, sin abrir las
# memorias: ya traen el suyo, y con sus 20 millones de contactos esos guiones no caben en 16 GB. Mientras corren, cada
# memoria es una caja donde no se rellena, con 1.5 um alrededor.
#
#   klayout -b -zz -r chip/relleno.py -rd output_file=salida.gds entrada.gds
# -----------------------------------------------------------------------------
import os
import pya

dibujo = pya.CellView.active().layout()
aparte = pya.Layout()
aparte.dbu = dibujo.dbu
memorias = {i.cell.name: i.cell for i in dibujo.top_cell().each_inst() if i.cell.name.startswith('RM_IHPSG13_')}
print('memorias tapadas:', sorted(memorias))
for nombre, memoria in memorias.items():
    caja = memoria.bbox().enlarged(round(1.5 / dibujo.dbu))
    aparte.create_cell(nombre).copy_tree(memoria)
    memoria.prune_subcells()
    memoria.clear()
    for capa in (1, 5, 8, 10, 30, 50):       # Activa, poly y Metal1 a Metal4; el 23 dice "aquí no"
        memoria.shapes(dibujo.layer(capa, 23)).insert(caja)

for parte in ('ActGatP', 'Metal', 'TopMetal'):
    print('relleno:', parte, flush=True)
    pya.Macro('%s/%s/libs.tech/klayout/tech/macros/sg13g2_filler_%s.lym' % (os.environ['PDK_ROOT'], os.environ['PDK'], parte)).run()

for nombre, memoria in memorias.items():
    memoria.clear()
    memoria.copy_tree(aparte.cell(nombre))
dibujo.write(output_file)                    # Lo da -rd
