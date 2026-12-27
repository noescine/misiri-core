# -----------------------------------------------------------------------------
# relleno.py: el relleno de activa, poly y metal que pide el proceso, con los guiones del PDK de IHP, sin abrir las
# memorias: ya traen el suyo, y con sus 20 millones de contactos esos guiones no caben en 16 GB. Mientras corren, cada
# memoria es una caja donde no se rellena, con 1.5 um alrededor. Donde hay muchos cables, los cuadros del PDK, que van en
# una reja fija, casi no caben: ahí se agregan tiras de 1 um de ancho, cada una donde quepa.
#
#   klayout -b -zz -r chip/relleno.py -rd output_file=salida.gds entrada.gds
# -----------------------------------------------------------------------------
import os
import pya

dibujo = pya.CellView.active().layout()
chip = dibujo.top_cell()
aparte = pya.Layout()
aparte.dbu = dibujo.dbu
memorias = {i.cell.name: i.cell for i in chip.each_inst() if i.cell.name.startswith('RM_IHPSG13_')}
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

um = round(1 / dibujo.dbu)
junto = round(0.42 * um)                     # Lo menos que deja el proceso entre un relleno y cualquier otro metal
def region(capa, tipo):
    return pya.Region(chip.begin_shapes_rec(dibujo.layer(capa, tipo))).merged()
dentro = region(39, 0).holes()               # Lo que rodea el sello
lado, paso = 800 * um, 400 * um              # Las ventanas en que el proceso mide cuánto metal hay: de 25 a 75 %
x0, y0 = chip.bbox().right - lado, chip.bbox().top - lado
ventanas = [pya.Region(pya.Box(x, y, x + lado, y + lado)) for x in (*range(0, x0, paso), x0) for y in (*range(0, y0, paso), y0)]
for metal, capa in ((2, 10), (3, 30), (4, 50), (5, 67)):
    cables, no = region(capa, 0), region(capa, 23) + region(160, 0)
    todo = cables + region(capa, 22)
    pocas = [v for v in ventanas if (todo & v).area() < 0.27 * (v - no).area()]
    print('Metal%d: a %d de %d ventanas les falta' % (metal, len(pocas), len(ventanas)), flush=True)
    donde = sum(pocas, pya.Region()).merged() & dentro
    for largo in (5, 3, 2, 1):
        x, y = (um, largo * um) if metal % 2 == 0 else (largo * um, um)
        una, varias = dibujo.create_cell('una'), dibujo.create_cell('varias')
        una.shapes(dibujo.layer(capa, 22)).insert(pya.Box(0, 0, x, y))
        hueco = donde - no - todo.sized(junto)
        hueco.fill_multi(varias, una.cell_index(), pya.Box(0, 0, x, y), pya.Vector(x + junto, 0), pya.Vector(0, y + junto), pya.Vector(junto, junto), None)
        tiras = pya.Region(varias.begin_shapes_rec(dibujo.layer(capa, 22)))
        tiras -= tiras.interacting(tiras.space_check(junto).polygons())     # Entre un pasillo y otro no mira la distancia
        chip.shapes(dibujo.layer(capa, 22)).insert(tiras)
        todo += tiras
        varias.delete()
        una.delete()

for nombre, memoria in memorias.items():
    memoria.clear()
    memoria.copy_tree(aparte.cell(nombre))
dibujo.write(output_file)                    # Lo da -rd
