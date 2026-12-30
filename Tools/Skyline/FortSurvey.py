"""Generate the playable 2Fort survey in cm. X runs between the flags.
The distinctive elevations follow the supplied TFC footage. Interior turns
outside the filmed routes are mirrored. Points describe standing surfaces.
"""
import json
from pathlib import Path

data=dict(version=2,id='2Fort',sourceId='q3f_2fort',mode='CTF',units='cm',
          bounds=[5600,1660,1840],
          ground=dict(id='bed',center=[0,0,-45],size=[11200,3320,90],material='concrete'),
          teams=[],decks=[],ramps=[],cover=[],pads=[],routes=[],links=[],elevators=[])
def block(key,x1,x2,y1,y2,z1,z2,material='concrete',deck=False):
    low,high=zip(*[sorted(pair) for pair in [(x1,x2),(y1,y2),(z1,z2)]])
    data['decks' if deck else 'cover'].append(dict(id=key,center=[(a+b)/2 for a,b in zip(low,high)],
        size=[b-a for a,b in zip(low,high)],material=material))
def path(key,pts):return dict(id=key,clearWidth=164,points=pts)
block('crossing',-1540,1540,-310,310,306,360,'rust',True)
for k in (-1,1):
    block('curb'+str(k),-1480,1480,k*286,k*310,360,406,'rust')
    block('retainer'+str(k),-5600,5600,k*1612,k*1660,0,1280,'rust')
    for s in (-1,1):
        block('post'+str(k)+str(s),s*1428,s*1520,k*256,k*330,406,458,'concrete')
        block('mooring'+str(k)+str(s),s*1428,s*1520,k*256,k*330,0,306,'rust')
def hall(s,k):
    return [[s*5060,0,0],[s*4690,0,0],[s*4690,k*880,0],[s*4360,k*880,0],
            [s*3880,k*880,224],[s*3400,k*880,448],[s*3140,k*880,448]]
def front(s,k):
    return hall(s,k)+[[s*2500,k*880,448],[s*2120,k*880,448],[s*1840,k*880,360],
                      [s*1690,k*880,360],[s*1690,k*440,360],[s*1690,0,360]]
def drains(s,k):
    return [[s*5060,0,0],[s*4690,0,0],[s*4690,k*360,0],[s*4350,k*360,0],
            [s*3880,k*360,0],[s*3480,k*360,0],[s*2980,k*360,0],[s*2980,k*880,0],
            [s*2200,k*880,0],[s*1690,k*880,0],[s*1290,k*880,0]]
for s,team in [(-1,'red'),(1,'blue')]:
    def wall(key,x1,x2,y1,y2,z1,z2,m='concrete',deck=False):
        block(team+'_'+key,s*x1,s*x2,y1,y2,z1,z2,m,deck)
    def floor(key,x1,x2,y1,y2,z):wall(key,x1,x2,y1,y2,z-44,z,'concrete',True)
    floor('apron',1540,1840,-1612,1612,360)
    floor('entry',2120,3400,-1612,1612,448)
    # Upper floor in pieces around the lobby drop openings and the lift shaft.
    def upper(key,x1,x2,y1,y2):wall('gallery_'+key,x1,x2,y1,y2,806,850)
    upper('front',2120,2640,-1160,1160)
    upper('span',2640,3020,-380,380)
    upper('middle',3020,4085,-1160,1160)
    upper('back',4315,4360,-1160,1160)
    data['elevators'].append(dict(id=team+'_lift',center=[s*4200,0,16],size=[220,220,32],bottomZ=0,topZ=850,period=11))
    floor('barracks',4360,5600,-1612,1612,850)
    floor('roof',2930,5600,-1612,1612,1310)
    floor('visor',2120,2930,-678,678,1310)
    floor('vault_ceiling',4360,5600,-1612,1612,460)
    wall('vault_lintel',4360,4400,-1612,1612,460,806,'rust')
    wall('undercroft',1540,2590,-600,600,0,316,'rust')
    wall('median',1840,2120,-600,600,316,360)
    wall('plinth',2100,2120,-600,600,360,448)
    wall('crest',2120,2250,-600,600,448,806,'corrugated')
    wall('sill',2120,2210,-1160,1160,850,930,'rust')
    wall('hood',2120,2240,-558,558,1170,1266,'rust')
    wall('vault_baffle',3820,4030,-190,190,0,806,'corrugated')
    wall('hall_core',2470,2880,-262,262,448,806,'rust')
    wall('rail',3340,3400,-540,540,448,549,'rust')
    wall('screen',3550,3700,-628,628,850,1266)
    wall('end',5520,5600,-1612,1612,0,1266)
    exits,returns,spawns=[],[],[]
    for k in (-1,1):
        def part(label,x1,x2,y1,y2,z1,z2,m='concrete'):
            wall(label+str(k),x1,x2,k*y1,k*y2,z1,z2,m)
        def ramp(label,a,b,y,width):
            data['ramps'].append(dict(id=team+'_'+label+str(k),start=[a[0]*s,k*y,a[1]],end=[b[0]*s,k*y,b[1]],width=width,material='rust'))
        part('drain_wall',1540,3400,1160,1612,0,316)
        part('landing',1840,2120,1160,1612,316,360)
        part('step',2100,2120,1160,1612,360,448)
        part('portal',2120,2250,1160,1612,448,1266,'rust')
        part('slit',2120,2420,558,678,930,1266,'corrugated')
        part('cheek',2210,2420,558,678,850,930,'corrugated')
        part('outer',2250,2930,1160,1612,806,1266,'rust')
        part('divider',3400,4340,1110,1160,0,806,'rust')
        part('loading',3400,4360,1160,1612,0,448)
        part('guard',3400,4360,516,540,0,806)
        # Meets the undercroft: no slit beside the culvert mouth.
        part('baffle',2590,2810,560,620,0,404)
        part('gallery_edge',2640,3020,720,1160,806,850)
        part('gallery_lift',4085,4315,115,1160,806,850)
        # Solid fronts for the tank banks drawn along these walls.
        part('vault_tanks',4390,5490,1174,1260,36,362)
        part('deploy_tanks',5450,5520,684,1400,948,1220)
        part('rear_bay',4360,5520,1260,1612,0,416,'rust')
        part('office',4400,4510,362,1100,850,1266)
        ramp('door',(1840,360),(2120,448),880,560)
        ramp('vault',(4360,0),(3400,448),825,570)
        ramp('upper',(3400,448),(4360,850),1386,452)
        up=hall(s,k)+[[s*3140,k*1386,448],[s*3400,k*1386,448],
            [s*4360,k*1386,850],[s*4740,k*1386,850]]
        for j in range(2):
            start=[s*5070,k*(456+j*493),850]
            spawns.append(start)
            exits.append(path(team+'_start'+str(len(exits)),[start,[s*5070,k*1386,850]]+up[::-1]))
        returns.append(path(team+'_return'+str(k),up+[[s*4740,k*226,850],[s*4130,k*226,850],
                [s*4130,k*870,850],[s*3620,k*870,850],[s*3140,k*870,850],[s*2520,k*870,850],[s*2520,k*440,850],[s*2520,0,850]]))
    data['teams'].append(dict(id=team,flag=[s*5060,0,0],capture=[s*2520,0,850],captureRadius=130,
        spawnYaw=0 if s<0 else 180,spawns=spawns,spawnExits=exits,returns=returns))
    data['links'].append(path(team+'_entry',[[s*3140,y,448] for y in (-880,-360,0,360,880)]))
    data['links'].append(path(team+'_gallery',[[s*3140,y,850] for y in (-870,-360,0,360,870)]))
    data['links'].append(path(team+'_doorway',[[s*2500,-880,448],[s*2350,-440,448],[s*2350,0,448],
                                                [s*2350,440,448],[s*2500,880,448]]))
    data['links'].append(path(team+'_lower',[[s*2980,-360,0],[s*2980,360,0]]))
for k in (-1,1):
    data['routes'].append(path('Bridge'+str(k),front(-1,k)+[[-1290,0,360],[0,0,360],[1290,0,360]]+front(1,k)[::-1]))
    data['routes'].append(path('Culvert'+str(k),drains(-1,k)+[[0,k*880,0]]+drains(1,k)[::-1]))
for x in (-1290,0,1290):
    data['links'].append(path('Underpass'+str(x),[[x,y,0] for y in (-880,-460,0,460,880)]))
file=Path(__file__).resolve().parents[2]/'Mods/Fortress/2Fort.map.json'
file.write_text(json.dumps(data,indent=1)+'\n',encoding='utf-8')

