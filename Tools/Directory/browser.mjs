const modes = { DM:'Deathmatch',TDM:'Team deathmatch',CTF:'Capture the flag',FREEZE:'Freeze Tag',INSTAFREEZE:'Instafreeze',INSTAGIB:'Instagib',SALTRUN:'Salt Run' };
const status = { match:'Compatible',build:'Different build',missing:'Profile unavailable',rules:'Different rules',unknown:'Unchecked' };
const switches = ['Low gravity','Double jump','Rocket jump','Fictional penetration'];
const mapLabel = map => map === 'PumpHouse' ? 'Pump House' : map;

export function filterServers(rows,{query='',mode='',open=false,match=false}) {
  const q = query.trim().toLowerCase();
  return rows.filter(r =>
    (!open || !r.full) && (!match || r.compatibility === 'match') && (!mode || r.playlist === mode) &&
    [r.map,mapLabel(r.map),r.profile,String(r.port)].some(value => value.toLowerCase().includes(q)));
}

export function modifiers(bits) {
  return switches.filter((_,index) => bits & (1 << index)).join('  /  ');
}

function start() {
  const byId = id => document.getElementById(id);
  let data = null;
  const cards = new Map();
  const text = (element,value) => {
    if (element.textContent !== value) element.textContent = value;
  };

  function update(row) {
    let card = cards.get(row.port);
    if (!card) {
      card = byId('listing').content.firstElementChild.cloneNode(true);
      cards.set(row.port,card);
      const copy = card.querySelector('button');
      copy.addEventListener('click',async () => {
        const address = copy.dataset.address;
        try {
          await navigator.clipboard.writeText(address);
          text(byId('notice'),'Copied ' + address);
        } catch {
          text(byId('notice'),address);
        }
      });
      const next = [...cards.keys()].filter(p => p > row.port).sort((a,b) => a-b)[0];
      byId('servers').insertBefore(card,cards.get(next) ?? null);
    }
    const set = (selector,value) => text(card.querySelector(selector),value);
    set('.mode',modes[row.playlist]);
    set('h2',mapLabel(row.map));
    set('.label',row.profile + '  /  ' + row.port);
    set('.score-label',['DM','INSTAGIB'].includes(row.playlist) ? 'Top scores' : 'Red vs blue');
    set('.score strong',row.scoreA + '  –  ' + row.scoreB);
    set('.score small','Goal ' + row.goal);
    set('.crowd strong',row.players + (row.capacity ? ' / ' + row.capacity : ''));
    set('.crowd small',row.full ? 'Full' : row.capacity ? 'Open' : 'Uncapped');
    card.querySelector('.compat').dataset.state = row.compatibility;
    set('.compat strong',status[row.compatibility]);
    set('.compat p',row.build);
    card.querySelector('.switches').hidden = !row.switches;
    set('.switches','Active switches    /    ' + modifiers(row.switches));
    const copy = card.querySelector('button');
    copy.dataset.address = row.address;
    copy.setAttribute('aria-label','Copy address for ' + mapLabel(row.map) + ' on port ' + row.port);
  }

  function render() {
    const all = data?.servers ?? [];
    const visible = filterServers(all,{
      query:byId('search').value, mode:byId('mode').value,
      open:byId('space').checked, match:byId('match').checked,
    });
    const connected = !!data && data.status !== 'offline';
    const count = visible.length;
    const players = visible.reduce((sum,row) => sum + row.players,0);
    byId('connection').classList.toggle('online',connected);
    text(byId('connection'),connected ? 'Online' : 'Offline');
    text(byId('summary'),count + ' of ' + all.length + ' servers  ·  ' + players + (players === 1 ? ' player' : ' players'));
    const notes = [];
    if (data?.invalid) notes.push(data.invalid + ' invalid listing(s) omitted.');
    if (data?.truncated) notes.push('Only the first 128 heartbeat files were checked.');
    if (data && (!data.build || !data.profilesKnown)) notes.push('Local build or profile information is unavailable.');
    byId('warning').hidden = !notes.length;
    text(byId('warning'),notes.join(' '));
    text(byId('build'),data?.build ? 'Local build ' + data.build : 'Build unavailable');
    for (const [port,card] of cards) {
      if (!visible.some(row => row.port === port)) {
        if (card.contains(document.activeElement)) byId('refresh').focus();
        card.remove();
        cards.delete(port);
      }
    }
    visible.forEach(update);
    byId('empty').hidden = count > 0;
    if (!count) {
      text(byId('empty-title'),!connected ? 'Directory offline' : all.length ? 'No matching servers' : 'No local servers');
      text(byId('empty-help'),!connected ? 'Check the directory process or use F9 in an arena to join directly.' :
        all.length ? 'Try a different search or clear a filter.' :
        'Start a local host with -ArenaDirectory to list it here. You can still join directly from the F9 menu.');
    }
  }

  let busy = false;
  async function refresh() {
    if (busy) return;
    busy = true;
    try {
      const result = await fetch('/v1/servers',{cache:'no-store',signal:AbortSignal.timeout(3000)});
      if (!result.ok) throw Error('directory unavailable');
      data = await result.json();
    } catch {data = null;}
    finally {busy = false;}
    render();
  }
  for (const id of ['search','mode','space','match']) byId(id).addEventListener('input',render);
  byId('refresh').addEventListener('click',refresh);
  const auto = byId('auto');
  auto.addEventListener('change',() => {if (auto.checked) refresh();});
  setInterval(() => {if (auto.checked) refresh();},2000);
  refresh();
}
if (typeof document !== 'undefined') start();
