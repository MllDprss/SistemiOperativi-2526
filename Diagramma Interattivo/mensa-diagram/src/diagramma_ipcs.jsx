import { useState } from "react";

const PROTO = {
  fork:  { color: '#94a3b8', dash: '5,3', short: 'FORK',  name: 'fork / execve' },
  mcp:   { color: '#4ade80', dash: '',    short: 'MCP',   name: 'Mess Control Protocol' },
  osp:   { color: '#c084fc', dash: '',    short: 'OSP',   name: 'Operator Scheduling Protocol' },
  sip:   { color: '#fb923c', dash: '',    short: 'SIP',   name: 'Service Interaction Protocol' },
  wnp:   { color: '#60a5fa', dash: '',    short: 'WNP',   name: 'Workstation Notification Protocol' },
  shmem: { color: '#22d3ee', dash: '',    short: 'SHM',   name: 'Shared Memory (IPC Sys V)' },
  sem:   { color: '#f472b6', dash: '',    short: 'SEM',   name: 'Semafori (IPC Sys V)' },
};

const PROTO_DESC = {
  fork:  'Il responsabile usa fork()+execve() per creare ogni processo figlio. argv contiene il path del file per ftok() e altri parametri (flag_ticket, id_gruppo per utenti; label per terminali). Tutti i figli entrano nello stesso process group pgid_figli tramite setpgid() → kill(-pgid_figli, SIGTERM) li termina tutti.',
  mcp:   'Mess Control Protocol. COMM_DISORDER e ADD_NEW_USERS → mq_comm_resp → RESPONSABILE. Request: {type(priorità), client(PID), payload}. Response: {type=PID_richiedente, status_code}. Tipi: PROC_INT(0xFD urgente), NEW_USRS(0xFE), COMM_DISRD(0xFF). Il responsabile elabora con mqueue_receive_nowait (non bloccante, ogni tick del clock).',
  osp:   'Operator Scheduling Protocol. Ogni giorno: array assegnazioni costruito (distribuzione proporzionale ai tempi di servizio, regola di Hamilton per i resti), shuffle Fisher-Yates, poi per ogni operatore: send(OSPRequest stazione) → receive(OSPResponse conferma). Protocollo sincrono: il responsabile aspetta la conferma di ogni operatore prima di passare al successivo.',
  sip:   'Service Interaction Protocol. Utente invia SIPRequest {type=PROC_WAIT, client(PID), time_enqueue, payload} nella coda della stazione. Operatore/terminale risponde SIPResponse {status_code, time_served, i_sem, price}. Il payload alla cassa è una bitmask octal: primo(01), secondo(02), caffè(04), sconto(010). Priorità coda: INT_SRVC > COMM_DISRD > PROC_RETR > PROC_WAIT.',
  wnp:   'Workstation Notification Protocol. Operatore che va in pausa invia WNPMessage {type=WNP_AVAIL, peer, payload=posto_liberato} su mq_seats. L\'operatore in coda (attendi_turno_di_lavoro) riceve, fa sem_lock(sem_seats[payload]) per occupare il posto e inizia a lavorare. Alla chiusura il responsabile fa broadcast di WNP_TYP_INT_WAIT per sbloccare tutti gli operatori ancora in attesa.',
  shmem: 'Shared Memory IPC System V. Ogni segmento ha un mutex interno (key_id+100). Funzioni: shmem_read/write (lock+memcpy+unlock atomico), shmem_read_lock+shmem_write_release (pattern per aggiornamenti multi-step, es. refill stazioni o statistiche). I 4 segmenti: Statistiche (aggiornate da opr+usr), Stazioni[4] (piatti+quantità+prezzi), AuxParams (n_nano_secs, discount, nof_pause), SimStatus (int: INIT→START_DAY→OPEN→CLOSE→END_DAY→END_SIM).',
  sem:   'Semafori IPC System V (set). sem_lock(-1 bloccante), sem_release(+1), sem_lock_nowait(IPC_NOWAIT), sem_wait_zero (attende valore=0, con timeout via semtimedop). Usi: sim_status(×3: resp SET/figli LOCK per cambio stato), ctrl(×3: resp WAIT_ZERO/figli LOCK a init+term), seats_operatori(×4: mutex postazioni lavoro), srvc_utenti(×4: barriera sincronizzazione operatore→utente dopo servizio), gruppi(×3: mutex+count+wait barrier), misc(ticket, tavoli, stdout, count_wt_operatori).',
};

const N = {
  resp:      { x:270, y:15,  w:200, h:52, label:'RESPONSABILE\nMENSA',  g:'proc',  c:'#052e16', b:'#4ade80' },
  opr:       { x:20,  y:128, w:118, h:48, label:'OPERATORE\n×N',        g:'proc',  c:'#172554', b:'#60a5fa' },
  usr:       { x:158, y:128, w:118, h:48, label:'UTENTE\n×N',           g:'proc',  c:'#431407', b:'#fb923c' },
  term:      { x:296, y:128, w:118, h:48, label:'TERMINALE\n×2',        g:'proc',  c:'#3b0764', b:'#c084fc' },
  comm:      { x:434, y:128, w:118, h:48, label:'COMM\nDISORDER',       g:'proc',  c:'#450a0a', b:'#ef4444' },
  addusr:    { x:572, y:128, w:118, h:48, label:'ADD NEW\nUSERS',       g:'proc',  c:'#450a0a', b:'#ef4444' },
  shm_stat:  { x:20,  y:264, w:115, h:40, label:'SHM\nStatistiche',     g:'shmem', c:'#082f49', b:'#22d3ee' },
  shm_staz:  { x:153, y:264, w:115, h:40, label:'SHM\nStazioni',        g:'shmem', c:'#082f49', b:'#22d3ee' },
  shm_aux:   { x:286, y:264, w:115, h:40, label:'SHM\nAuxParams',       g:'shmem', c:'#082f49', b:'#22d3ee' },
  shm_sim:   { x:419, y:264, w:115, h:40, label:'SHM\nSimStatus',       g:'shmem', c:'#082f49', b:'#22d3ee' },
  mq_comm:   { x:20,  y:378, w:107, h:40, label:'MQ\nComm Resp',        g:'mq',    c:'#1c0a00', b:'#fb923c' },
  mq_assign: { x:141, y:378, w:107, h:40, label:'MQ\nAssign Opr',       g:'mq',    c:'#1c0a00', b:'#fb923c' },
  mq_srvc:   { x:262, y:378, w:107, h:40, label:'MQ Srvc\n×4 staz',    g:'mq',    c:'#1c0a00', b:'#fb923c' },
  mq_seats:  { x:383, y:378, w:107, h:40, label:'MQ Seats\n×4 staz',   g:'mq',    c:'#1c0a00', b:'#fb923c' },
  mq_ticket: { x:504, y:378, w:107, h:40, label:'MQ\nTicket',           g:'mq',    c:'#1c0a00', b:'#fb923c' },
  mq_tavoli: { x:625, y:378, w:107, h:40, label:'MQ\nTavoli',           g:'mq',    c:'#1c0a00', b:'#fb923c' },
  sem_sim:   { x:20,  y:491, w:107, h:40, label:'SEM\nSimStatus ×3',    g:'sem',   c:'#2d0018', b:'#f472b6' },
  sem_ctrl:  { x:141, y:491, w:107, h:40, label:'SEM Ctrl\n×3',         g:'sem',   c:'#2d0018', b:'#f472b6' },
  sem_seats: { x:262, y:491, w:107, h:40, label:'SEM Seats\n×4',        g:'sem',   c:'#2d0018', b:'#f472b6' },
  sem_srvc:  { x:383, y:491, w:107, h:40, label:'SEM Srvc\n×4',         g:'sem',   c:'#2d0018', b:'#f472b6' },
  sem_groups:{ x:504, y:491, w:107, h:40, label:'SEM Gruppi\n×3',       g:'sem',   c:'#2d0018', b:'#f472b6' },
  sem_misc:  { x:625, y:491, w:107, h:40, label:'SEM Misc\n×4',         g:'sem',   c:'#2d0018', b:'#f472b6' },
};

const nb = id => ({ x: N[id].x + N[id].w / 2, y: N[id].y + N[id].h });
const nt = id => ({ x: N[id].x + N[id].w / 2, y: N[id].y });

const curve = (p1, p2) => {
  const dy = Math.abs(p2.y - p1.y);
  const dx = p2.x - p1.x;
  const cx = dx * 0.05, cy = dy * 0.5;
  return `M${p1.x},${p1.y} C${p1.x+cx},${p1.y+cy} ${p2.x-cx},${p2.y-cy} ${p2.x},${p2.y}`;
};

const EDGES = [
  { id:'f1', f:'resp', t:'opr',       p:'fork',  l:'fork+execve → bin/operatore' },
  { id:'f2', f:'resp', t:'usr',       p:'fork',  l:'fork+execve → bin/utente (argv: ftok_path, flag_ticket, id_gruppo)' },
  { id:'f3', f:'resp', t:'term',      p:'fork',  l:'fork+execve → bin/terminale (argv: ftok_path, label TIMBRATRICE|TAVOLI)' },
  { id:'f4', f:'resp', t:'comm',      p:'fork',  l:'fork+execve → bin/communication_disorder' },
  { id:'f5', f:'resp', t:'addusr',    p:'fork',  l:'fork+execve → bin/add_new_users' },
  { id:'m1', f:'comm',   t:'mq_comm', p:'mcp',   l:'MCP COMM_DISRD (0xFF): payload = durata disservizio in minuti simulati' },
  { id:'m2', f:'addusr', t:'mq_comm', p:'mcp',   l:'MCP NEW_USRS (0xFE): payload = numero nuovi utenti da creare' },
  { id:'m3', f:'resp',   t:'mq_comm', p:'mcp',   l:'MCP Response (type=PID_richiedente): SUCCESS / REJECTED / ERROR' },
  { id:'o1', f:'resp', t:'mq_assign', p:'osp',   l:'OSP ASSIGN_OPR: {type, client=PID_resp, payload=TipoStazione}' },
  { id:'o2', f:'opr',  t:'mq_assign', p:'osp',   l:'OSP Response (type=PID_resp): SUCCESS/ERROR + conferma stazione' },
  { id:'p1', f:'usr',  t:'mq_srvc',   p:'sip',   l:'SIP PROC_WAIT: {client, time_enqueue, payload=idx_piatto}' },
  { id:'p2', f:'opr',  t:'mq_srvc',   p:'sip',   l:'SIP Response: AVAILABLE (i_sem=posto_assegn) o FINISHED (piatto esaurito)' },
  { id:'p3', f:'resp', t:'mq_srvc',   p:'sip',   l:'SIP INT_SRVC broadcast (×NOF_WORKERS per staz): congedo operatori' },
  { id:'p4', f:'usr',  t:'mq_ticket', p:'sip',   l:'SIP PROC_WAIT: richiesta timbratrice' },
  { id:'p5', f:'term', t:'mq_ticket', p:'sip',   l:'SIP Response timbratrice: AVAILABLE o STOP_WAIT' },
  { id:'p6', f:'resp', t:'mq_ticket', p:'sip',   l:'SIP INT_SRVC: ferma timbratrice alla chiusura' },
  { id:'p7', f:'usr',  t:'mq_tavoli', p:'sip',   l:'SIP PROC_WAIT: richiesta tavolo, payload=num_membres gruppo' },
  { id:'p8', f:'term', t:'mq_tavoli', p:'sip',   l:'SIP Response tavoli: AVAILABLE o STOP_WAIT' },
  { id:'p9', f:'resp', t:'mq_tavoli', p:'sip',   l:'SIP INT_SRVC: ferma terminale tavoli alla chiusura' },
  { id:'w1', f:'opr',  t:'mq_seats',  p:'wnp',   l:'WNP AVAIL: {payload=posto_liberato} — operatore va in pausa' },
  { id:'w2', f:'resp', t:'mq_seats',  p:'wnp',   l:'WNP INT_WAIT broadcast: congeda operatori in attesa posto' },
  { id:'s1', f:'resp', t:'shm_stat',  p:'shmem', l:'R/W: shmem_read_lock → operaz. fine giornata → shmem_write_release' },
  { id:'s2', f:'opr',  t:'shm_stat',  p:'shmem', l:'R/W: aggiorna piatti serviti/avanzati, ricavo, pause, operatori attivi' },
  { id:'s3', f:'usr',  t:'shm_stat',  p:'shmem', l:'R/W: aggiorna tempi medi attesa (timbratrice, stazioni, tavoli)' },
  { id:'s4', f:'resp', t:'shm_staz',  p:'shmem', l:'W: inizializzazione menu+quantità + refill (read_lock→modifica→write_release)' },
  { id:'s5', f:'opr',  t:'shm_staz',  p:'shmem', l:'R/W: read_lock → verifica quantità → decrementa → write_release' },
  { id:'s6', f:'usr',  t:'shm_staz',  p:'shmem', l:'R: shmem_read → legge menu per scegliere il piatto' },
  { id:'s7', f:'opr',  t:'shm_aux',   p:'shmem', l:'R: n_nano_secs, discount_percent, nof_pause' },
  { id:'s8', f:'usr',  t:'shm_aux',   p:'shmem', l:'R: n_nano_secs, avg_srvc_ticket' },
  { id:'s9', f:'term', t:'shm_aux',   p:'shmem', l:'R: n_nano_secs, avg_srvc_ticket' },
  { id:'s10',f:'comm', t:'shm_aux',   p:'shmem', l:'R: n_nano_secs (per calcolare durata disservizio in ns)' },
  { id:'s11',f:'addusr',t:'shm_aux',  p:'shmem', l:'R: parametri ausiliari necessari al processo' },
  { id:'s12',f:'resp', t:'shm_sim',   p:'shmem', l:'W: scrive nuovo stato (0xFF→0x00→0x01→0x02→0x03→0x04)' },
  { id:'s13',f:'opr',  t:'shm_sim',   p:'shmem', l:'R: legge stato corrente dopo sblocco semaforo sim_status' },
  { id:'s14',f:'usr',  t:'shm_sim',   p:'shmem', l:'R: legge stato corrente dopo sblocco semaforo sim_status' },
  { id:'s15',f:'term', t:'shm_sim',   p:'shmem', l:'R: legge stato corrente dopo sblocco semaforo sim_status' },
  { id:'s16',f:'comm', t:'shm_sim',   p:'shmem', l:'R: CHECK_SIM_STATUS_FOR_COMM_DISRD → solo START_DAY o OPEN' },
  { id:'s17',f:'addusr',t:'shm_sim',  p:'shmem', l:'R: CHECK_SIM_STATUS_FOR_NEW_USRS → non INIT e non END_SIM' },
  { id:'e1', f:'resp', t:'sem_sim',   p:'sem',   l:'sem_set_value(NOF_WORKERS / NOF_USERS×2 / NUM_TERMINALI)' },
  { id:'e2', f:'opr',  t:'sem_sim',   p:'sem',   l:'sem_lock(IDX_SEGNALA_OPERATORI): si blocca in attesa cambio stato' },
  { id:'e3', f:'usr',  t:'sem_sim',   p:'sem',   l:'sem_lock(IDX_SEGNALA_UTENTI): si blocca in attesa cambio stato' },
  { id:'e4', f:'term', t:'sem_sim',   p:'sem',   l:'sem_lock(IDX_SEGNALA_TERMINALI): si blocca in attesa cambio stato' },
  { id:'e5', f:'resp', t:'sem_ctrl',  p:'sem',   l:'sem_set_value(N) poi sem_wait_zero(timeout=5s): attende tutti i figli' },
  { id:'e6', f:'opr',  t:'sem_ctrl',  p:'sem',   l:'sem_lock(-1): decrementa per notificare init/term al responsabile' },
  { id:'e7', f:'usr',  t:'sem_ctrl',  p:'sem',   l:'sem_lock(-1): decrementa per notificare init/term al responsabile' },
  { id:'e8', f:'term', t:'sem_ctrl',  p:'sem',   l:'sem_lock(-1): decrementa per notificare init/term al responsabile' },
  { id:'e9', f:'opr',  t:'sem_seats', p:'sem',   l:'sem_lock_nowait(occupa) / sem_release(lascia) postazione lavoro' },
  { id:'e10',f:'opr',  t:'sem_srvc',  p:'sem',   l:'sem_release(posto_assegn): sblocca utente dopo tempo di servizio' },
  { id:'e11',f:'usr',  t:'sem_srvc',  p:'sem',   l:'sem_lock(i_sem da SIPResponse): si blocca in attesa fine servizio' },
  { id:'e12',f:'resp', t:'sem_groups',p:'sem',   l:'sem_set_value: init mutex(1), count(N_membri), wait(0) per ogni gruppo' },
  { id:'e13',f:'usr',  t:'sem_groups',p:'sem',   l:'barriera gruppo: mutex lock, wait semaphore, attende tutti i membri' },
  { id:'e14',f:'usr',  t:'sem_misc',  p:'sem',   l:'sem_ticket_utenti (contatore timbratrice) + sem_stdout (mutex log)' },
  { id:'e15',f:'term', t:'sem_misc',  p:'sem',   l:'sem_ticket_utenti + sem_tavoli (contatore posti) + sem_stdout' },
  { id:'e16',f:'opr',  t:'sem_misc',  p:'sem',   l:'sem_count_wt_operatori (operatori in coda posto) + sem_stdout' },
  { id:'e17',f:'resp', t:'sem_misc',  p:'sem',   l:'sem_stdout (inizializzato a 1) + sem_ticket_utenti (init a 1)' },
];

export default function DiagrammaIpcs() {
  const [hover, setHover] = useState(null);
  const [filter, setFilter] = useState(null);

  const getOp = (edge) => {
    const a = hover === edge.f || hover === edge.t;
    const m = filter === edge.p;
    if (hover && filter) return (a && m) ? 0.9 : 0;
    if (hover) return a ? 0.85 : 0;
    if (filter) return m ? 0.85 : 0;
    return 0.18;
  };

  const connectedProtos = hover
    ? [...new Set(EDGES.filter(e => e.f === hover || e.t === hover).map(e => e.p))]
    : [];

  return (
    <div style={{
      width: '100%', height: '100%', 
      background: '#020817', padding: '16px 20px', boxSizing: 'border-box',
      fontFamily: "'Courier New', monospace",
      display: 'flex', flexDirection: 'column', overflow: 'hidden'
    }}>
      
      {/* 1. HEADER */}
      <div style={{ flexShrink: 0 }}>
        <h1 style={{ textAlign: 'center', fontSize: '18px', letterSpacing: '3px', color: '#cbd5e1', margin: '0 0 16px', textTransform: 'uppercase' }}>
          Architettura IPC — Simulazione Mensa
        </h1>

        <div style={{ display: 'flex', gap: '10px', justifyContent: 'center', marginBottom: '16px', flexWrap: 'wrap' }}>
          {Object.entries(PROTO).map(([k, v]) => (
            <button key={k}
              onClick={() => setFilter(f => f === k ? null : k)}
              style={{
                background: filter === k ? v.color + '22' : 'transparent',
                color: v.color,
                border: `1.5px solid ${v.color}${filter === k ? '' : '55'}`,
                borderRadius: '6px', padding: '6px 14px',
                fontSize: '13px', cursor: 'pointer', fontWeight: 'bold',
                letterSpacing: '1px', fontFamily: 'inherit',
                transition: 'border-color 0.15s',
              }}
            >{v.short}</button>
          ))}
        </div>
      </div>

      {/* 2. CORPO CENTRALE */}
      <div style={{ flex: 1, minHeight: 0, display: 'flex', alignItems: 'center', justifyContent: 'center' }}>
        <svg viewBox="0 0 760 548" style={{ width: '100%', height: '100%', maxWidth: '920px' }}>
          <defs>
            {Object.entries(PROTO).map(([k, v]) => (
              <marker key={k} id={`a-${k}`} viewBox="0 0 8 8" refX="7" refY="4" markerWidth="5" markerHeight="5" orient="auto-start-reverse">
                <path d="M0,0 L8,4 L0,8 Z" fill={v.color} />
              </marker>
            ))}
          </defs>

          {/* Sfondi Aree (Testi resi visibili e grandi) */}
          <rect x={8} y={8} width={744} height={190} rx={6} fill="#4ade8007" stroke="#4ade8018" strokeWidth={1} />
          <text x={670} y={26} fill="#94a3b8" fontSize={12} fontFamily="monospace" fontWeight="bold">PROCESSI</text>

          <rect x={8} y={254} width={744} height={58} rx={5} fill="#22d3ee07" stroke="#22d3ee22" strokeWidth={1} />
          <text x={16} y={247} fill="#94a3b8" fontSize={12} fontFamily="monospace" fontWeight="bold" letterSpacing={1}>SHARED MEMORY</text>

          <rect x={8} y={366} width={744} height={60} rx={5} fill="#fb923c07" stroke="#fb923c22" strokeWidth={1} />
          <text x={16} y={359} fill="#94a3b8" fontSize={12} fontFamily="monospace" fontWeight="bold" letterSpacing={1}>MESSAGE QUEUES</text>

          <rect x={8} y={479} width={744} height={60} rx={5} fill="#f472b607" stroke="#f472b622" strokeWidth={1} />
          <text x={16} y={472} fill="#94a3b8" fontSize={12} fontFamily="monospace" fontWeight="bold" letterSpacing={1}>SEMAPHORES</text>

          {/* Frecce */}
          {EDGES.map(edge => {
            const op = getOp(edge);
            const p1 = nb(edge.f), p2 = nt(edge.t);
            const act = hover === edge.f || hover === edge.t || filter === edge.p;
            return (
              <path key={edge.id} d={curve(p1, p2)} fill="none"
                stroke={PROTO[edge.p].color} strokeWidth={act ? 2.2 : 1}
                strokeDasharray={PROTO[edge.p].dash} opacity={op}
                markerEnd={`url(#a-${edge.p})`}
                style={{ transition: 'opacity 0.15s', pointerEvents: 'none' }}
              ><title>{edge.l}</title></path>
            );
          })}

          {/* Nodi (Font testuali aumentati) */}
          {Object.entries(N).map(([id, node]) => {
            const isHov = hover === id;
            const dim = hover && !isHov;
            const lines = node.label.split('\n');
            return (
              <g key={id} onMouseEnter={() => setHover(id)} onMouseLeave={() => setHover(null)} style={{ cursor: 'pointer' }}>
                <rect x={node.x} y={node.y} width={node.w} height={node.h} rx={5}
                  fill={node.c} stroke={node.b} strokeWidth={isHov ? 2.5 : 1.5}
                  opacity={dim ? 0.28 : 1} style={{ pointerEvents: 'all' }} 
                />
                {lines.map((ln, i) => (
                  <text key={i} x={node.x + node.w / 2} y={node.y + node.h / 2 + (i - (lines.length - 1) / 2) * 14}
                    textAnchor="middle" dominantBaseline="middle" fill={node.b} 
                    fontSize={id === 'resp' ? 14 : 11} 
                    fontFamily="monospace" fontWeight={id === 'resp' ? 'bold' : 'normal'}
                    opacity={dim ? 0.35 : 1} style={{ pointerEvents: 'none' }}
                  >{ln}</text>
                ))}
              </g>
            );
          })}
        </svg>
      </div>

      {/* 3. FOOTER (Riquadro Testo) */}
      <div style={{ flexShrink: 0, marginTop: '8px' }}>
        <div style={{
          maxWidth: '880px', margin: '0 auto', padding: '14px 20px',
          background: '#08101f', border: `1px solid ${filter ? PROTO[filter].color + '45' : '#1e293b'}`,
          borderRadius: '8px', fontSize: '14px', lineHeight: 1.6, color: '#cbd5e1', 
          height: '110px', overflowY: 'auto', boxSizing: 'border-box',
          transition: 'border-color 0.2s',
        }}>
          {filter
            ? <><span style={{ color: PROTO[filter].color, fontWeight: 'bold' }}>[{PROTO[filter].name}]&nbsp;</span>{PROTO_DESC[filter]}</>
            : hover
            ? <span>
                <span style={{ color: N[hover].b, fontWeight: 'bold' }}>{N[hover].label.replace('\n', ' ')}</span>
                <span style={{ color: '#94a3b8' }}> — protocolli o ipcs: </span>
                {connectedProtos.map(p => (
                  <span key={p} style={{ color: PROTO[p].color, marginRight: '10px', fontWeight: 'bold' }}>{PROTO[p].short}</span>
                ))}
              </span>
            : <span style={{ color: '#94a3b8' }}>Hover su un nodo per evidenziare le connessioni · Click su un protocollo per filtrare e leggere la descrizione · Tooltip sulle frecce = dettaglio messaggio</span>
          }
        </div>

        {/* Legenda Colori */}
        <div style={{ maxWidth: '880px', margin: '12px auto 0', display: 'flex', gap: '20px', justifyContent: 'center', flexWrap: 'wrap', fontSize: '12px', fontWeight: 'bold' }}>
          {[['#4ade80','PROCESSI'],['#22d3ee','SHARED MEM'],['#fb923c','MSG QUEUES'],['#f472b6','SEMAPHORES']].map(([c,l]) => (
            <span key={l} style={{ color: c, letterSpacing: '1px', opacity: 0.8 }}>■ {l}</span>
          ))}
        </div>
      </div>
    </div>
  );
}