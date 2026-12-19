"""Run from repo root with Python 3, Pillow, ndspy and an original rom.nds."""
import csv
import json
import re
import struct
import sys
from pathlib import Path
from collections import defaultdict
from PIL import Image
from ndspy import rom, narc

sys.path.insert(0, 'scripts/build')
from build_learnsets import load_tutor_move_list
from gen_wild_species_held_items import sanitize_table_held_item

out = Path('website/pokedex')
out.mkdir(parents=True, exist_ok=True)


def read(path):
    return Path(path).read_text(encoding='utf-8-sig')


def rows(path):
    return list(csv.DictReader(read('data/'+path+'.tsv').splitlines(), delimiter='\t'))


def constants(file, prefix):
    return {int(i): k for k, i in re.findall(r'^#define '+prefix+r'_(\w+)\s+(\d+)\b', read('include/constants/'+file+'.h'), re.M)}


def blocks(path, prefix):
    parts = re.split(r'\['+prefix+r'_(\w+)\s*\]\s*=\s*\{', read('data/'+path+'.c'))
    return dict(zip(parts[1::2], parts[2::2]))


flags = dict(re.findall(r'^#define (CHAMPIONS_\w+)\s+([01])',read('include/config.h'),re.M))


def field(s, name):
    value = re.search(r'\.'+name+r'\s*=\s*("[^"]*"|\{[^}]*\}|[^,\n]+)', s)[1].strip('" ')
    cond = re.fullmatch(r'\(\((CHAMPIONS_\w+)\) \? \((\w+)\) : \((\w+)\)\)',value)
    return cond[2 if flags[cond[1]]=='1' else 3] if cond else value


def clean(s):
    return re.sub(r'\\+n|\s+', ' ', s).strip()


def label(s):
    return s.replace('_', ' ').title().replace('Kings Rock', 'King’s Rock')


def unique(values):
    return list(dict.fromkeys(values))


def table(path):
    return dict(re.findall(r'\[SPECIES_(\w+)\s*\]\s*=\s*(\w+)', read('data/'+path+'.c')))


def key(s):
    return re.sub('[^a-z0-9♀♂]', '', s.lower())


species = constants('species', 'SPECIES')
ids = {species[i]: i for i in range(1, 494)}
ids.update(LARVESTA=636, VOLCARONA=637, SYLVEON=700, OBSTAGOON=862, PERRSERKER=863,
           CURSOLA=864, SIRFETCHD=865, MR_RIME=866, WYRDEER=899, KLEAVOR=900,
           URSALUNA=901, SNEASLER=903, OVERQWIL=904, ANNIHILAPE=979, CLODSIRE=980, FARIGIRAF=981, DUDUNSPARCE=982)
internal = {k: i for i, k in species.items()}
personal = blocks('Species', 'SPECIES')
evolutions = blocks('Evolutions', 'SPECIES')
evolutions['EEVEE'] += read('data/eevee_extra_evolutions.h')
hidden = table('HiddenAbilityTable')
experience = table('BaseExperienceTable')
learn = json.loads(read('data/learnsets/learnsets.json'))
items = constants('item', 'ITEM')
types = constants('pokemon', 'TYPE')
growth = constants('pokemon', 'GROWTH')
groups = constants('pokemon', 'EGG_GROUP')
ability_ids = {k: i for i, k in constants('ability', 'ABILITY').items()}
abilities = read('data/text/720.txt').splitlines()
descriptions = read('data/text/722.txt').splitlines()
base = rom.NintendoDSRom.fromFile('rom.nds')
vanilla = narc.NARC(base.getFileByName('a/0/0/2')).files
old_evos = narc.NARC(base.getFileByName('a/0/3/4')).files
names = {k: field(personal[k], 'name') for k in ids}
names['DUDUNSPARCE'] = 'Dudunsparce'
stats = ['HP','Attack','Defense','Sp. Atk','Sp. Def','Speed']
order = [0,1,2,4,5,3]
chart = re.sub(r'#if TYPE_EFFECTIVENESS_GEN < 6.*?#endif', '', read('include/battle_type_matchups.inc'), flags=re.S)
matchups = defaultdict(dict)
for a,b,m in re.findall(r'{ TYPE_(\w+), TYPE_(\w+), TYPE_MUL_(\w+) }', chart):
    if a in types.values():
        matchups[label(a)][label(b)] = dict(NO_EFFECT=0, NOT_EFFECTIVE=0.5, SUPER_EFFECTIVE=2)[m]

machines = defaultdict(list)
# Only the original machine slots are distributed. TM10 is exclusive to wild Unown.
for move,kind,num in re.findall(r'(MOVE_\w+),\s*//\s*(TM|HM)(\d+)\b', read('src/item.c').split('sMachineMoves[]')[1].split('// HM07 (ORAS)')[0]):
    machines[move].append(f'{kind}{int(num):02}')
assert [c for codes in machines.values() for c in codes] == [f'{k}{i:02}' for k,end in [('TM',92),('HM',8)] for i in range(1,end+1)]
tutors = set(load_tutor_move_list('src/field/move_tutor.c'))
move_data = blocks('Moves','MOVE')
moves = {}


def move(k):
    if k not in moves:
        s = move_data[k[5:]]
        moves[k] = [field(s,'fullName'),label(field(s,'type')[5:]),label(field(s,'split')[6:]),
                    field(s,'power'),field(s,'accuracy'),field(s,'pp'),clean(field(s,'description'))]
        if k == 'MOVE_BARB_BARRAGE':
            moves[k][-1] = f"Has a {field(s,'effectChance')}% chance to poison the target. Power doubles if the target is already poisoned."
    return k


def learnset(k):
    ls = learn['SPECIES_'+k]
    result = defaultdict(list)
    for entry in ls['LevelMoves']:
        level = entry['Level']
        result['Level' if level else 'Evolution'].append([level or 'Evo', move(entry['Move'])])
    # Match write_machine_data in scripts/build/build_learnsets.py.
    compatible = set(ls['MachineMoves']) | {e['Move'] for e in ls['LevelMoves']}
    for m in sorted(compatible) if k != 'UNOWN' else ():
        for code in machines[m]:
            result[code[:2]].append([code,move(m)])
    for cat in ('TM','HM'):
        if cat in result:
            result[cat].sort()
    for cat in ('Egg','Tutor'):
        for m in ls[cat+'Moves']:
            if cat == 'Egg' or m in tutors:
                result[cat].append([cat,move(m)])
    return result


def typing(k):
    return unique(map(label,re.findall('TYPE_(\\w+)',field(personal[k],'types'))))


stones = dict(Fire='Fire Stone',Water='Water Stone',Grass='Leaf Stone',Electric='Thunder Stone',
              Ice='Ice Stone',Steel='Metal Coat',Ghost='Dusk Stone')
methods = re.findall(r'\bEVO_(\w+)',read('include/pokemon.h').split('typedef enum EvoMethod')[1].split('}')[0])


def evolution(method, param, target):
    if method == 'AMOUNT_OF_CRITICAL_HITS':
        return f'Land {param} critical hits before switching or fainting, then win the battle'
    item = label(items[int(param)] if param.isdigit() else param.removeprefix('ITEM_'))
    if method.startswith('LEVEL'):
        extra = {'ATK_GT_DEF':'Attack > Defense','ATK_LT_DEF':'Attack < Defense','ATK_EQ_DEF':'Attack = Defense',
                 'PID_LO':'personality dependent','PID_HI':'personality dependent','NINJASK':'',
                 'SHEDINJA':'empty party slot + Poké Ball','MALE':'male','FEMALE':'female','':''}[method[6:]]
        return 'Lv. '+param+(' · '+extra if extra else '')
    return dict(STONE=item, STONE_MALE=item+' · male', STONE_FEMALE=item+' · female',
                TRADE='Trade', TRADE_ITEM='Trade holding or use '+item,
                FRIENDSHIP='160 friendship', FRIENDSHIP_DAY='160 friendship · day',
                FRIENDSHIP_NIGHT='160 friendship · night', HAS_MOVE='Level up knowing '+label(param[5:]),
                HAS_MOVE_TYPE='160 friendship + Fairy move', ITEM_NIGHT='Level up holding '+item+' at night',
                ITEM_DAY='Level up holding '+item+' by day', BEAUTY='Beauty ≥ '+param,
                MAGNETIC_FIELD='Level up on Route 10', MOSSY_ROCK='Level up in Ilex or Viridian Forest',
                ICY_ROCK='Level up in Ice Path or Seafoam Islands', OTHER_PARTY_MON='Level up with '+label(param[8:])+' in party')[method]


def edges(k):
    result = defaultdict(list)
    for method,param,target in re.findall(r'{ EVO_(\w+), (\w+), SPECIES_(\w+) }',evolutions[k]):
        if target not in ids:
            continue
        result[target].append(evolution(method,param,target))
        if method=='LEVEL' and target not in ('METANG','METAGROSS'):
            for t in typing(target):
                if t in stones:
                    result[target].append(f'{stones[t]} at Lv. {max(1,(int(param)*9+9)//10-3)}+')
    return result


families = {key(row['Name']):row for row in rows('ecology/ecology_families')}
locations = defaultdict(list)
for row in rows('ecology/ecology_compat_by_family'):
    locations[key(row['family_name'])].extend(filter(None,row['routes_and_methods'].split('; ')))
wild = rows('synthetic_evolution_thresholds')
paths = dict(re.findall(r'pokemonpic/(\d+)-03.NCGR: (.*?)/male/front.png',read('data/graphics/pokegra.mk')))
sheets = [Image.new('RGBA',(80*24,80*((len(ids)+23)//24))) for _ in range(4)]


def sprites(k,index):
    folder = Path(paths[f'{internal[k]:04}'])
    for gender in ('male','female'):
        if (folder/gender/'front.png').stat().st_size:
            break
    front,back = [Image.open(folder/gender/(side+'.png')).crop((0,0,80,80)) for side in ('front','back')]
    for sheet,img,pal in zip(sheets,[front,front,back,back],[front,back,front,back]):
        copy = img.copy()
        copy.putpalette(pal.getpalette())
        copy.info['transparency'] = 0
        sheet.paste(copy.convert('RGBA'),(index%24*80,index//24*80))


dex = []
for index,(k,n) in enumerate(ids.items()):
    s = personal[k]
    def number(name):
        return int(field(s,name))

    def spread(name):
        return list(map(int,re.findall(r'=\s*(\d+)',field(s,name))))

    def tags(name,prefix):
        return unique(map(label,re.findall(prefix+r'_(\w+)',field(s,name))))

    a = [ability_ids[x] for x in re.findall(r'ABILITY_(\w+)',field(s,'abilities')) if x!='NONE']
    h = ability_ids[hidden[k][8:]]
    held = [label(sanitize_table_held_item(field(s,x))[5:]) for x in ('common','rare')]
    if k=='UNOWN':
        held = ['TM10','None']
    evo = edges(k)
    changes = {}
    def compare(name,before,after):
        if before != after:
            changes[name] = [before,after]

    if n<=493:
        old = vanilla[n]
        for i,j in enumerate(order):
            compare(stats[i],old[j],spread('baseStats')[i])
        compare('Types',unique(label(types[x]) for x in old[6:8]),typing(k))
        compare('Abilities',[abilities[x] for x in old[22:24] if x],[abilities[x] for x in a])
        compare('Catch rate',old[8],number('catchRate'))
        compare('Hatch cycles',old[17],number('hatchCycles'))
        compare('Gender ratio',old[16],191 if number('genderRatio')==190 else number('genderRatio'))
        compare('Growth',label(growth[old[19]]),label(field(s,'expRate')[7:]))
        compare('Egg groups',unique(label(groups[x]) for x in old[20:22]),tags('eggGroups','EGG_GROUP'))
        compare('Held items',[label(items[x]) for x in struct.unpack_from('<HH',old,12)],held)
        points = int.from_bytes(old[10:12],'little')
        compare('EV yield',[(points>>(2*j))&3 for j in order],spread('evYields'))
        previous = defaultdict(list)
        for m,p,t in struct.iter_unpack('<HHH',old_evos[n][:42]):
            if not t:
                continue
            method = methods[m]
            arg = str(p)
            if method=='HAS_MOVE':
                arg = 'MOVE_'+constants('moves','MOVE')[p]
            if method=='OTHER_PARTY_MON':
                arg = 'SPECIES_'+species[p]
            desc = evolution(method,arg,species[t]).replace('160 friendship','220 friendship')
            if method in ('MAGNETIC_FIELD','ICY_ROCK','MOSSY_ROCK'):
                desc = 'Requires a location outside HeartGold'
            previous[species[t]].append(desc.replace('holding or use','holding'))
        for target in unique([*previous,*evo]):
            compare('→ '+names[target],previous.get(target,['—']),evo.get(target,['—']))
    else:
        changes['Roster'] = ['Absent','Added to HeartGold']
    sprites(k,index)
    dex.append(dict(id=n,name=names[k],index=index,types=typing(k),stats=spread('baseStats'),ev=spread('evYields'),
                    entry=clean(field(s,'pokedexEntry')),category=field(s,'classification'),height=number('heightDecimetres')/10,
                    weight=number('weightHectograms')/10,catchRate=number('catchRate'),friendship=number('baseFriendship'),
                    gender=number('genderRatio'),cycles=number('hatchCycles'),growth=label(field(s,'expRate')[7:]),
                    eggs=tags('eggGroups','EGG_GROUP'),exp=int(experience[k]),held=held,
                    abilities=[[abilities[x],clean(descriptions[x]),i==len(a)] for i,x in enumerate(a+[h]) if x],
                    evo={ids[t]:v for t,v in evo.items()},changes=changes,learn=learnset(k)))

habitats = {}
for row in families.values():
    name = row['Name']
    special = row['Special']
    habitats[key(name)] = dict(name=name,rarity=row['Rarity'],time=row['Nocturnal'],
        special={'Weirdo':'Special encounter','Future-12. Unown collection quest':'Ruins of Alph'}.get(special,special),
        fixed=row['Required on Route'],routes=sorted(set(locations[key(name)])),
        terrain=[x for x in ['Field','Mountain','Forest','Cave','Ruins','Tower','Headbutt','Rock Smash','Bug Catching Contest'] if row[x]])
for i,sheet in enumerate(sheets):
    sheet.save(out/('sprites'+str(i)+'.png'))
# Keep the homepage independent of the complete Pokédex download.
starters = Image.new('RGBA',(12*80,80))
for slot,n in enumerate([1,152,252,387,4,155,255,390,7,158,258,393]):
    x,y = (n-1)%24*80,(n-1)//24*80
    starters.paste(sheets[0].crop((x,y,x+80,y+80)),(slot*80,0))
starters.save(out.parent/'starters.png')
data = dict(dex=dex,moves=moves,chart=matchups,habitats=habitats,wild=wild,babies=read('data/encounter_babies.txt').splitlines())
(out/'data.js').write_text('const DATA = '+json.dumps(data,ensure_ascii=False,separators=(',',':'))+';\n',encoding='utf8')
print(len(dex),'species,',len(moves),'moves,',len(habitats),'families')

