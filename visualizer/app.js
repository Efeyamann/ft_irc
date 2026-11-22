const functions = window.FT_IRC_FUNCTIONS || [];

const steps = [
  {cat:"Başlangıç",title:"Programı oluştur",code:"Server server(port, password);",text:"main.cpp port ve password'u doğrular, sonra Server nesnesi kurulur.",source:"main.cpp / Server::Server",node:"server"},
  {cat:"Soket",title:"socket() ile fd aç",code:"socket(AF_INET, SOCK_STREAM, 0)",text:"Kernel bir listening fd verir. Başarısızsa _listenFd -1'den büyük olmalıdır.",source:"Server.cpp: Server()",node:"listen"},
  {cat:"Soket",title:"SO_REUSEADDR ayarla",code:"setsockopt(..., SO_REUSEADDR, ...)",text:"Sunucu tekrar başlatıldığında adresi yeniden kullanma izni isteyebilir.",source:"Server.cpp: Server()",node:"listen"},
  {cat:"Adres",title:"Adres ve portu hazırla",code:"htons(port) + htonl(INADDR_ANY)",text:"Port ve IPv4 adresi ağ byte sırasına dönüştürülür; sockaddr_in doldurulur.",source:"Server.cpp: Server()",node:"listen"},
  {cat:"Soket",title:"bind() ve listen()",code:"bind(fd, &addr, len); listen(fd, SOMAXCONN);",text:"Socket yerel porta bağlanır ve gelen TCP bağlantılarını beklemeye geçer.",source:"Server.cpp: Server()",node:"listen"},
  {cat:"Kabul",title:"accept() yeni fd verir",code:"accept(_listenFd, &addr, &len)",text:"Bekleyen bağlantı alınır. Dönecek fd listen fd'den farklı bir istemci fd'sidir.",source:"Server.cpp: acceptClient()",node:"clients"},
  {cat:"Non-blocking",title:"fcntl() ile hazır ol",code:"fcntl(fd, F_SETFL, O_NONBLOCK)",text:"İstemci fd'si bloklamayan moda alınır.",source:"Server.cpp: acceptClient()",node:"clients"},
  {cat:"Poll",title:"Tek poll() döngüsü",code:"poll(&fds[0], fds.size(), -1)",text:"Listening fd ve istemci fd'leri tek listede beklenir. fds listesi her tur yeniden kurulur.",source:"Server.cpp: run()",node:"listen"},
  {cat:"Okuma",title:"POLLIN → recv()",code:"recv(c.fd, buf, sizeof(buf), 0)",text:"Hazır olan baytlar readClient() içinde c.inbuf'a eklenir.",source:"Server.cpp: readClient()",node:"clients"},
  {cat:"Ayrıştırma",title:"Satırları birleştir",code:"inbuf.find('\\n') -> execute()",text:"Paketler parçalı da gelebilir. Tam '\\n' bulununca son '\r' silinir ve execute() çağrılır.",source:"Server.cpp: readClient()",node:"clients"},
  {cat:"Yazma",title:"POLLOUT → send()",code:"send(c.fd, outbuf.data(), outbuf.size(), 0)",text:"outbuf doluysa POLLOUT istenir. Yazılan bayt kadar kuyruktan silinir; kalan varsa istek devam eder.",source:"Server.cpp: writeClient()",node:"clients"},
  {cat:"Kapatma",title:"close() ile temizle",code:"closing && outbuf.empty() -> close(fd)",text:"İstemci closing durumuna girince çıkış yayını kuyruğa eklenir ve çıktı boşaldığında fd silinir.",source:"Server.cpp: removeClosedClients()",node:"clients"}
];

let stepIndex = -1;
let timer = null;

function setStep(index) {
  stepIndex = Math.max(-1, Math.min(index, steps.length - 1));
  document.querySelectorAll(".timeline button").forEach((b,i) => {
    b.className = i < stepIndex ? "done" : i === stepIndex ? "current" : "";
  });
  document.querySelectorAll(".node").forEach(n => n.classList.remove("active"));
  document.querySelectorAll(".packet").forEach(p => p.classList.remove("on"));
  document.getElementById("stepNumber").textContent = String(stepIndex + 1).padStart(2,"0");
  if (stepIndex < 0) return;
  const s = steps[stepIndex];
  document.getElementById("eventCategory").textContent = s.cat;
  document.getElementById("eventTitle").textContent = s.title;
  document.getElementById("eventCode").textContent = s.code;
  document.getElementById("eventText").textContent = s.text;
  document.getElementById("eventSource").textContent = s.source;
  if (stepIndex >= 0) document.querySelector(".node." + s.node)?.classList.add("active");
  if (stepIndex === 7) document.getElementById("pollPacket").classList.add("on");
  if (stepIndex >= 5) document.getElementById("packet").classList.add("on");
  if (stepIndex >= 5 && stepIndex <= 11) {
    document.getElementById("clientNodes").innerHTML = '<div class="client-chip">fd 4 · alice<br><small>POLLIN / POLLOUT</small></div>';
  }
  if (stepIndex === 0) {
    document.getElementById("serverState").textContent = "Server nesnesi";
  } else if (stepIndex >= 1) {
    document.getElementById("serverState").textContent = "Çalışıyor";
  }
  if (stepIndex >= 1) { document.getElementById("listenFd").textContent = "listen_fd = 3"; document.getElementById("listenState").textContent = "Listening"; }
}

function resetFlow() {
  clearInterval(timer); timer=null; document.getElementById("playBtn").textContent="Oynat";
  stepIndex=-1;
  document.getElementById("stepNumber").textContent="00";
  document.getElementById("eventCategory").textContent="Başlangıç";
  document.getElementById("eventTitle").textContent="Sıfırdan başla";
  document.getElementById("eventCode").textContent="Server server(port, password);";
  document.getElementById("eventText").textContent="Akışı başlat veya sonraki adımla ilerle.";
  document.getElementById("eventSource").textContent="main.cpp / Server::Server";
  document.getElementById("serverState").textContent="Hazırlanıyor";
  document.getElementById("listenFd").textContent="listen_fd = ?";
  document.getElementById("listenState").textContent="Kapalı";
  document.getElementById("clientNodes").innerHTML="<em>Henüz bağlantı yok</em>";
  document.querySelectorAll(".node,.packet").forEach(n => n.classList.remove("active","on"));
  document.querySelectorAll(".timeline button").forEach(b => b.className="");
}

const timeline = document.getElementById("timeline");
steps.forEach((s,i) => {
  const b=document.createElement("button"); b.textContent=String(i+1).padStart(2,"0"); b.title=s.title;
  b.addEventListener("click",()=>setStep(i)); timeline.appendChild(b);
});
document.getElementById("resetBtn").addEventListener("click",resetFlow);
document.getElementById("stepBtn").addEventListener("click",()=>setStep(stepIndex+1));
document.getElementById("playBtn").addEventListener("click",e=>{
  if (timer) { clearInterval(timer); timer=null; e.currentTarget.textContent="Oynat"; return; }
  if (stepIndex >= steps.length-1) resetFlow();
  e.currentTarget.textContent="Dur";
  timer=setInterval(()=>{ if(stepIndex>=steps.length-1){clearInterval(timer);timer=null;e.currentTarget.textContent="Oynat";return;} setStep(stepIndex+1); },850);
});

const scenarioView = document.getElementById("scenarioView");
function renderScenario(name) {
  if (name==="line") {
    scenarioView.innerHTML = `
      <h3>recv() parçaları tek IRC satırında birleşir</h3>
      <div class="packet-row">
        <div class="packet-box"><strong>recv #1</strong><code>com</code></div><span class="arrow">→</span>
        <div class="packet-box"><strong>recv #2</strong><code>man</code></div><span class="arrow">→</span>
        <div class="packet-box"><strong>recv #3</strong><code>d\\n</code></div>
      </div>
      <div class="scenario-note">Her paket c.inbuf'a eklenir. <code>inbuf.find('\\n')</code> tam satırı bulunca satırı çıkarır ve <code>execute()</code> çağrılır.</div>
      <div class="buffer">${["c","o","m","m","a","n","d","\\n"].map((x,i)=>`<span class="byte ${i<7?"complete":""}">${x}</span>`).join("")}</div>
      <p class="scenario-note"><b>Son satır:</b> <code>command</code> → bu kodda örneğin bilinmeyen komut <code>421</code> cevabı verebilir.</p>`;
  } else if (name==="outbuf") {
    scenarioView.innerHTML = `
      <h3>outbuf doluysa POLLOUT; yazılan baytlar kuyruktan silinir</h3>
      <div class="packet-row">
        <div class="packet-box"><strong>outbuf</strong><code>:001 ... 24 bayt</code></div><span class="arrow">→ POLLOUT →</span>
        <div class="packet-box"><strong>send()</strong><code>10 bayt yazdı</code></div>
      </div>
      <div class="scenario-note">İlk send yalnızca 10 bayt yazdıysa 14 bayt outbuf'ta kalır. Poll listesinde istemci için POLLOUT istekli tutulur.</div>
      <div class="buffer">${["y","a","z","ı","l","a","n"].map(x=>`<span class="byte complete">${x}</span>`).join("")}<span class="arrow"> + kalan 14 bayt</span></div>
      <p class="scenario-note"><b>Doğru kurallar:</b> outbuf dolu → <code>POLLOUT</code>. send kısmi → yazılan kadar sil. outbuf boş → POLLOUT isteği kaldırılır.</p>`;
  } else {
    scenarioView.innerHTML = `
      <h3>Kayıt, üç mesajla tamamlanır</h3>
      <div class="packet-row">
        <div class="packet-box"><strong>1</strong><code>PASS password</code></div><span class="arrow">→</span>
        <div class="packet-box"><strong>2</strong><code>NICK alice</code></div><span class="arrow">→</span>
        <div class="packet-box"><strong>3</strong><code>USER ...</code></div>
      </div>
      <div class="scenario-note">NICK veya USER geldiğinde <code>tryRegister()</code> kontrol edilir. PASS, NICK ve USER doğruysa bağlantı <code>001–004</code> tarzı hoş geldin cevapları alabilir.</div>
      <div class="buffer"><span class="byte">PASS</span><span class="byte complete">NICK</span><span class="byte complete">USER</span><span class="arrow">→ tryRegister()</span></div>`;
  }
}
document.querySelectorAll("[data-scenario]").forEach(b=>b.addEventListener("click",()=>{
  document.querySelectorAll("[data-scenario]").forEach(x=>x.classList.remove("active")); b.classList.add("active"); renderScenario(b.dataset.scenario);
}));
renderScenario("line");

const categories=["Tümü",...new Set(functions.map(f=>f.category))];
let activeCategory="Tümü";
function usageClass(u){ return u.normalize("NFD").replace(/[\u0300-\u036f]/g,"").toLowerCase(); }
function renderFunctions() {
  const query=document.getElementById("functionSearch").value.trim().toLowerCase();
  const filtered=functions.filter(f=>{
    const inCategory=activeCategory==="Tümü"||f.category===activeCategory;
    const hay=(f.name+" "+f.purpose+" "+f.category).toLowerCase();
    return inCategory && hay.includes(query);
  });
  document.getElementById("functionCount").textContent=`${filtered.length} / ${functions.length}`;
  document.getElementById("functionGrid").innerHTML=filtered.map(f=>`
    <article class="function-card" tabindex="0">
      <div class="card-head"><h3>${f.name}</h3><span class="usage ${usageClass(f.usage)}">${f.usage}</span></div>
      <p>${f.purpose}</p>
      <div class="card-meta"><span>${f.category}</span><span>ft_irc: ${f.usage}</span></div>
      <div class="card-detail">
        <code>${f.signature}</code>
        <dl>
          <dt>Dönüş</dt><dd>${f.returns}</dd>
          <dt>Örnek</dt><dd><code>${f.example}</code></dd>
          <dt>Dikkat</dt><dd>${f.caution}</dd>
          ${f.verify?`<dt>Doğrula</dt><dd class="verify">${f.verify}</dd>`:""}
          <dt>Kaynak</dt><dd>${f.source}</dd>
        </dl>
        <span class="man-link">${f.man}</span>
      </div>
    </article>`).join("");
  document.querySelectorAll(".function-card").forEach(card=>{
    const toggle=()=>card.classList.toggle("open");
    card.addEventListener("click",toggle);
    card.addEventListener("keydown",e=>{if(e.key==="Enter"||e.key===" ") {e.preventDefault();toggle();}});
  });
}
const filters=document.getElementById("categoryFilters");
categories.forEach(c=>{
  const b=document.createElement("button"); b.textContent=c;
  if(c==="Tümü") b.classList.add("active");
  b.addEventListener("click",()=>{activeCategory=c;document.querySelectorAll("#categoryFilters button").forEach(x=>x.classList.remove("active"));b.classList.add("active");renderFunctions();});
  filters.appendChild(b);
});
document.getElementById("functionSearch").addEventListener("input",renderFunctions);
renderFunctions();
