# ZEPICA — Gerçek Model Seçimi ve Entegrasyon Ön Araştırması (Aşama 1)

- **Araştırma Tarihi:** 2026-12-03
- **Kapsam:** Salt-okunur mimari inceleme, açık kaynaklı görsel/anime üretim modellerinin karşılaştırılması, AMD/Linux donanım uyumluluğu ve bağımsız ürün entegrasyon planı.
- **Kısıt:** Bu aşamada model indirme, paket kurma, kaynak kodu veya kullanıcı yapılandırması değişikliği yapılmamıştır.

---

## 1. Mevcut Mimari

`services/zepica/` dizini C++20 ve Qt6 (`Core`, `Gui`, `Network`, `Qml`, `Quick`, `QuickControls2`) tabanlı, bağımsız derlenebilen bir görsel üretim alt sistemidir.

### 1.1 CLI ve GUI Mimarisi
- **Çekirdek Kütüphane (`zethropol_zepica_core`):**
  - `src/ZepicaTypes.{h,cpp}`: `StyleMode` (`Anime`, `Photorealistic`), `BackendKind` (`LocalDev`, `AnchaRemote`), `StyleProfile` (6 yerleşik profil: `anime-cel`, `anime-cinematic`, `anime-neon`, `photo-studio`, `photo-cinematic`, `photo-architectural`), `GenerationRequest`, `GenerationRecord`, girdi doğrulama (`validateRequest`) ve ANCHA iş yükü oluşturucu (`buildAnchaJobPayload`).
  - `src/ZepicaEngine.{h,cpp}`: Üretim orkestrasyonu (`generate`), ANCHA iş zarfı yürütme (`executeAnchaEnvelope`), HTTP işçi istemcisi (`fetchImageFromWorker`) ve yerel deterministik önizleme üreticisi (`renderLocalDevPreview`).
  - `src/ZepicaStore.{h,cpp}`: Atomik PNG/JSON yazımı (`QSaveFile`), SHA-256 doğrulama özeti hesaplama ve `history.json` geçmiş yönetimi. Varsayılan veri dizini `~/.local/share/zethropol-zepica` (çıktılar `outputs/` altında).
  - `src/ZepicaModel.{h,cpp}`: QML arayüzüne bağlı `QAbstractListModel` katmanı; profil listeleme, üretim tetikleme, filtreleme ve kayıt silme.
- **CLI İkili Dosyası (`zethropol-zepica-cli`, `src/cli_main.cpp`):**
  - Headless çalışmayı garantilemek için `QT_QPA_PLATFORM=offscreen` varsayılanı kullanır.
  - Desteklenen bayraklar: `--prompt`, `--negative`, `--mode`, `--profile`, `--width` (256..2048, 64 katı), `--height`, `--steps` (1..150), `--cfg` (1.0..20.0), `--seed`, `--output-dir`, `--backend`, `--ancha-endpoint`, `--ancha-job`, `--list-profiles`, `--history`, `--json`.
- **GUI İkili Dosyası (`zethropol-zepica`, `src/studio_main.cpp` + `qml/Main.qml`):**
  - Neon Navy Qt6/QML masaüstü stüdyo arayüzü; `ZepicaModel` üzerinden doğrudan `ZepicaEngine` ile konuşur.

### 1.2 Görsel Üretim, Model Çağrısı ve Çıktı Yönetimi
- **Yerel Geliştirme Yedeği (`local-dev`):** `QPainter` ile deterministik (seed tabanlı) gradyan, bokeh/cel-shading katmanları ve alt köşe ZEPICA meta veri rozeti çizer. Gerçek sinir ağı çıkarımı (inference) yoktur.
- **Harici/Yerel İşçi Çağrısı (`fetchImageFromWorker`):**
  - `ZEPICA_BACKEND_URL` veya `ZETHROPOL_PROFILE=ancha-prod` + `ANCHA_PROD_ZEPICA_URL` tanımlıysa `buildAnchaJobPayload()` JSON yükünü HTTP POST ile gönderir.
  - Yanıt olarak ham PNG baytları (`\x89PNG`) veya JSON içinde `imageBase64` / `image_base64` kabul eder; `QImage::loadFromData()` ile doğrular.
  - Zaman aşımı varsayılan 10.000 ms'dir (`ZEPICA_BACKEND_TIMEOUT_MS` ile 200..120.000 ms arası ayarlanabilir).
  - İşçi erişilemezse veya hata dönerse sessizce `local-dev-fallback` moduna düşer ve nedeni `fallbackReason` alanına yazar.
- **Desteklenen Dosya Formatları:**
  - Çıktı görseli: yalnızca **PNG** (`*.png`, `QImage::Format_RGBA8888`, SHA-256 ile mühürlü).
  - Meta veri: kayıt başına **JSON** (`*.json`) ve toplu geçmiş (`history.json`).
  - Girdi görseli (img2img, inpainting, referans karakter görseli, maske, poz iskeleti): **henüz desteklenmiyor**.

### 1.3 ANCHA ile Entegrasyon Sözleşmesi
- ANCHA (`services/ancha/src/AnchaOrchestrator.cpp`) isteğe bağlı üst orkestratör olarak `zethropol-zepica-cli --ancha-job <tmp.json> --output-dir <dir>` çağrısını yürütür.
- Sözleşme şeması: `schema: "zethropol.zepica.ancha-job.v1"`, `subsystem: "ZEPICA"`.
- `ZepicaEngine::executeAnchaEnvelope()` zarfı doğrular, `parameters` içinden `prompt`, `negativePrompt`, `styleMode`, `profileId`, `width`, `height`, `steps`, `cfgScale`, `seed` alanlarını okur, `generate()` çağırır ve `artifactType: "image/png"`, `imagePath`, `metadataPath`, `sha256`, `backendMode`, `status` alanlarını içeren JSON sonuç döner.
- ZEPICA'nın çalışması için ANCHA'ya bağımlılığı yoktur; ANCHA yalnızca ZEPICA CLI'sini çağıran isteğe bağlı bir orkestrasyon katmanıdır.

---

## 2. Gerçek Model Bağlamak İçin Eksik Entegrasyon Parçaları

1. **Bağımsız Yerel Inference Çalışma Zamanı (Model Runner):**
   - Şu an `ZEPICA_BACKEND_URL` bir HTTP işçisi bekliyor ancak ZEPICA'nın kendi yönettiği bir yerel inference servisi veya alt süreç (`stable-diffusion.cpp` / Python worker) yok.
2. **Model Yönetimi ve Kayıt Defteri (Model Registry):**
   - Model indirme, SHA-256 doğrulama, disk konumu yönetimi (`~/.local/share/zethropol-zepica/models/`), aktif checkpoint/VAE/LoRA/IP-Adapter seçimi ve lisans/sürüm meta verisi eksik.
3. **Yapılandırma Dosyası Okuyucusu:**
   - `config/zepica.conf.example` mevcut ancak `ZepicaEngine` şu an yalnızca ortam değişkenlerini (`ZEPICA_BACKEND_URL`, `ZEPICA_BACKEND_TIMEOUT_MS`) okuyor; INI/conf dosyasından kalıcı backend/model ayarı yüklemiyor.
4. **Girdi Sözleşmesi Genişletmeleri (Karakter Tutarlılığı & Düzenleme):**
   - `GenerationRequest` yalnızca metinden görsele (`txt2img`) alanlarını içeriyor. Şunlar eksik:
     - `taskType` (`txt2img`, `img2img`, `inpaint`, `variation`, `character_sheet`)
     - `initImagePath`, `maskImagePath`, `denoiseStrength`
     - `referenceImages[]` + `identityWeight` (IP-Adapter / FaceID / Kontext için)
     - `controlNetType` (`openpose`, `canny`, `depth`, `lineart`) + `controlImagePath` + `controlWeight` (ileride 2D animasyon poz/çizgi tutarlılığı için)
     - `modelId`, `loraStack[]`, `sampler`, `scheduler`
5. **Uzun Süreli Asenkron Üretim ve İlerleme Bildirimi:**
   - Mevcut `fetchImageFromWorker()` bloklayıcı `QEventLoop` kullanıyor ve en fazla 120 sn zaman aşımına izin veriyor. Düşük VRAM/CPU offload senaryolarında (özellikle dev-pc'de) üretim 120 saniyeyi aşabilir; GUI donmasını önlemek için asenkron iş kuyruğu, adım bazlı ilerleme (`step i/N`) ve iptal (`cancel`) mekanizması gereklidir.
6. **Otomatik Fallback Kontrolü:**
   - Gerçek model istendiğinde hata durumunda sessizce `QPainter` sahte görseline düşmek yerine kullanıcıya açık hata/durum seçimi sunulmalıdır (`strict` vs `allow_fallback`).

---

## 3. Model Karşılaştırması

Araştırma tarihi: **2026-12-03**. ZEPICA'nın temel ihtiyaçları (metinden görsel, anime karakter tasarımı, karakter tutarlılığı, görsel düzenleme/varyasyon, 2D animasyon üretim hattına katkı, Linux/AMD uyumluluğu ve ticari lisans) esas alınmıştır.

| Kriter | Illustrious XL (v2.0+) | Animagine XL 4.0 | FLUX.1 [schnell] | Qwen-Image / Qwen-Image-Edit |
| :--- | :--- | :--- | :--- | :--- |
| **Model Ailesi & Sürüm** | SDXL tabanlı (~2.6B–3B), Onoma.AI (v2.0+) | SDXL tabanlı (~2.6B–3B), Cagliostro Research Lab (v4.0) | DiT (~12B), Black Forest Labs (`FLUX.1-schnell`) | MMDiT (~20B orijinal; ~7B Qwen-Image-2.1), Alibaba Qwen |
| **Çıktı & Yetenekler** | Yüksek kaliteli anime/illüstrasyon, güçlü Danbooru etiket uyumu, karakter tasarımı, IP-Adapter + ControlNet + LoRA ile karakter tutarlılığı ve 2D animasyon kare hazırlığı | Temiz anime cel-shading ve sinematik anime estetiği, metinden görsel, SDXL LoRA/ControlNet/IP-Adapter uyumlu | Genel amaçlı + fotogerçekçi + stilize üretim; 1–4 adımda hızlı üretim; yüksek metin/kompozisyon sadakati | Metinden görsel + doğrudan metin talimatlı görsel düzenleme (`Qwen-Image-Edit`), metin render ve tutarlı sahne/karakter düzenleme |
| **Gerçek Donanım Gereksinimi** | FP16: 6–8 GB VRAM (rahat: 12 GB+); GGUF Q4/Q8 (`stable-diffusion.cpp`): ~4–6 GB VRAM | FP16: ~5.6–8 GB VRAM (rahat: 12 GB+); GGUF Q4: <4 GB VRAM | FP16: 24 GB+ VRAM; FP8/Q8: 12–16 GB; GGUF Q4_K_S: 6–8 GB VRAM (4 GB + RAM offload mümkün ama yavaş) | 20B BF16: 45–48 GB VRAM; 8-bit: 22–24 GB; 4-bit: 11–16 GB. 7B (2.1) BF16: ~16 GB; FP8/INT4: 4–8 GB |
| **Linux / AMD Uyumluluğu** | `stable-diffusion.cpp` (Vulkan: Polaris dahil, ROCm: RDNA2/3+); PyTorch ROCm + ComfyUI/diffusers (yalnızca ROCm destekli modern AMD GPU'larda) | Illustrious XL ile aynı SDXL çalışma zamanı; `stable-diffusion.cpp` Vulkan ile RX 560D'de dahi düşük çözünürlükte test edilebilir | `stable-diffusion.cpp` (Vulkan/ROCm/CPU) + GGUF ile geniş AMD uyumluluğu; PyTorch ROCm'da 12–16 GB+ kartlarda akıcı | PyTorch ROCm (16–24 GB+ modern AMD GPU) veya 7B için kuantize Vulkan/ncnn; Polaris/4 GB VRAM için pratik değil |
| **Lisans & Ticari Kullanım** | **CreativeML Open RAIL-M** (`creativeml-openrail-m`, resmî `OnomaAIResearch/Illustrious-XL-v2.0` kartı; RAIL++-M değildir): Ticari kullanıma RAIL kısıtları dâhilinde izin verir. Kurulum öncesi resmî depo lisansı zorunlu olarak yeniden doğrulanmalıdır | **CreativeML Open RAIL++-M**: Ticari kullanıma izin verir (RAIL kullanım kısıtları ve türevlerde lisans devri şartı ile) | **Apache 2.0**: Tam ticari kullanım, değiştirme ve dağıtım serbestisi (Not: `FLUX.1-dev` ticari değildir, karıştırılmamalı) | Orijinal `Qwen-Image` ve `Qwen-Image-Edit`: **Apache 2.0** (ticari kullanım serbest). Not: `Qwen-Image-2.1` gibi yeni alt sürümlerde lisans farkı olabileceğinden indirme öncesi depo lisansı doğrulanmalı |
| **Güçlü Yönler** | Anime karakter tasarımında güçlü ekosistem; CLIP tabanlı IP-Adapter Plus + ControlNet OpenPose/Lineart + LoRA ile karakter tutarlılığı ve 2D animasyon uyumu (FaceID non-commercial olduğu için hariç tutulur; uyumluluk testle doğrulanmalıdır) | Temiz anime çizgisi, ZEPICA'nın mevcut `anime-cel` / `anime-cinematic` profilleriyle doğrudan örtüşür, SDXL ekosistemiyle tam uyumlu | En temiz ticari lisans (Apache 2.0), 1–4 adımda hızlı üretim, ZEPICA'nın `photorealistic` profilleri için güçlü | Doğal dil ile doğrudan görsel düzenleme ve varyasyon (inpainting maskesi çizmeden düzenleme), güçlü metin anlama |
| **Zayıf Yönler** | Danbooru etiket tarzı prompt mühendisliği ister; doğal dilde FLUX/Qwen kadar esnek değil | Doğal dil uyumu FLUX/Qwen'in gerisinde; fotogerçekçi mod için uygun değil | Anime cel-shading'de Illustrious/Animagine kadar uzman değil; T5-XXL + CLIP-L ek bellek/disk yükü getirir | 20B sürümü çok ağır VRAM ister; AMD/ROCm ve 4-bit kuantizasyon desteği SDXL kadar olgun değil |
| **İndirme Boyutu (Yaklaşık)** | ~6.5 GB (FP16 safetensors) veya ~2.5–4.5 GB (GGUF Q4–Q8) + opsiyonel IP-Adapter/ControlNet (~1.5–3 GB) | ~6.5 GB (FP16 safetensors) veya ~2.5–4.5 GB (GGUF Q4–Q8) | ~24 GB (FP16), ~12 GB (FP8/Q8), ~6.8 GB (Q4_K_S) + T5-XXL (~4.5–9 GB) + CLIP-L + VAE | 20B: ~40 GB (BF16) / ~12–15 GB (4-bit); 7B: ~14 GB (BF16) / ~4–7 GB (kuantize) |
| **Önerilen Inference Altyapısı** | Erken test: `stable-diffusion.cpp` (Vulkan); Üretim: ZEPICA Worker (`diffusers` ROCm veya headless ComfyUI grafiği) | `stable-diffusion.cpp` (Vulkan) veya ZEPICA Worker (`diffusers` / headless ComfyUI) | `stable-diffusion.cpp` (Vulkan/ROCm GGUF) veya `diffusers` | `diffusers` (PyTorch ROCm) veya ComfyUI headless (yüksek VRAM üretim makinesinde) |

**Kaynak Bağlantıları (2026-12-03):**
- Illustrious XL v2.0 (Resmî): `https://huggingface.co/OnomaAIResearch/Illustrious-XL-v2.0`
- Animagine XL 4.0 (Resmî): `https://huggingface.co/cagliostrolab/animagine-xl-4.0`
- FLUX.1 [schnell] (Resmî): `https://huggingface.co/black-forest-labs/FLUX.1-schnell`
- Qwen-Image / Qwen-Image-Edit (Resmî): `https://huggingface.co/Qwen/Qwen-Image`, `https://huggingface.co/Qwen/Qwen-Image-Edit`
- `stable-diffusion.cpp` (Resmî): `https://github.com/leejet/stable-diffusion.cpp`
- IP-Adapter (Resmî): `https://github.com/tencent-ailab/IP-Adapter`
- InsightFace Lisans Koşulları: `https://github.com/deepinsight/insightface`

> **Resmî Checkpoint vs. Topluluk Kuantize (GGUF) Ayrımı:** Yukarıdaki modellerin resmî dağıtımları FP16/BF16 `.safetensors` formatındadır. `GGUF` (`Q4_K_S`, `Q8_0` vb.) sürümleri topluluk tarafından dönüştürülmüş üçüncü taraf ağırlıklardır; resmî üretici garantisi taşımaz, kalite kaybı veya `stable-diffusion.cpp` sürüm uyumsuzluğu gösterebilir ve indirme öncesi kaynak depo + SHA-256 kontrolü gerektirir.

---

## 4. Donanım Uyumluluğu (AMD / Linux Gerçekçi Değerlendirme)

### 4.1 AMD / Linux / ROCm vs. Vulkan Gerçek Destek Durumu
- **RX 560D (Polaris / `gfx803`, 4 GB VRAM):** AMD ROCm resmî olarak Polaris (`gfx803`) mimarisini desteklememektedir; PyTorch ROCm'u bu kartta zorlamak kırılgan ve üretim dışı bir yoldur. Buna karşılık **Mesa RADV Vulkan** sürücüsü Linux'ta kararlıdır ve **`stable-diffusion.cpp` (`-DSD_VULKAN=ON`)** Polaris dahil eski AMD GPU'larda Vulkan compute shader'ları üzerinden çalışabilir. Ancak RX 560D + 4 GB VRAM kombinasyonunda Vulkan desteği **kesin bir performans veya üretim garantisi değil, yalnızca deneysel smoke-test hedefi** olarak konumlandırılmalıdır; 4 GB VRAM sınırı nedeniyle OOM/RAM taşması veya çok uzun süreler yaşanabilir.
- **Orta Seviye ve Güçlü Modern AMD GPU'lar (RDNA2 / RDNA3 / RDNA4 — ör. RX 6700 XT / 6800 / 7700 XT / 7800 XT / 7900 XT / 7900 XTX / 9070 XT):** Linux'ta hem **ROCm (PyTorch ROCm, ComfyUI, diffusers)** hem de **Vulkan (`stable-diffusion.cpp`)** desteklenir. Özellikle RDNA3 (16–24 GB VRAM) kartlarda PyTorch ROCm ile FP16/BF16 çıkarım, IP-Adapter ve ControlNet akıcı çalışır.

### 4.2 Donanım Katmanlarına Göre Uyumluluk Matrisi

| Donanım Katmanı | Örnek Profil | Çalıştırılabilecek Modeller | Beklenen RAM / VRAM | Disk İhtiyacı | Notlar |
| :--- | :--- | :--- | :--- | :--- | :--- |
| **1. Mevcut Geliştirme PC (Erken Test)** | Ryzen 5 3600, 32 GB RAM, AMD RX 560D (4 GB VRAM) | SDXL GGUF Q4 (`Animagine XL 4.0` / `Illustrious XL`) veya SD 1.5 smoke-test (`stable-diffusion.cpp` Vulkan veya CPU+RAM) | VRAM: 3–4 GB (sınırda), Sistem RAM: 8–16 GB | 10–15 GB | ROCm yok; yalnızca **deneysel smoke-test hedefi** olarak Vulkan (`stable-diffusion.cpp`) veya CPU denenmelidir. Performans/süre garantisi yoktur; gerçek kararlılık ve süre ölçümle doğrulanmalıdır. |
| **2. Orta Seviye AMD GPU** | 12–16 GB VRAM (ör. RX 6700 XT 12 GB, RX 7800 XT 16 GB) | `Illustrious XL` / `Animagine XL 4.0` (FP16 + IP-Adapter + ControlNet), `FLUX.1 [schnell]` (GGUF Q4–Q6 / FP8) | VRAM: 8–14 GB, Sistem RAM: 16–32 GB | 25–40 GB | ZEPICA'nın ana hedef üretim seviyesi. Anime + fotogerçekçi çift model ve karakter tutarlılığı rahat çalışır. |
| **3. Güçlü Üretim GPU'su** | 24 GB+ VRAM (ör. RX 7900 XTX 24 GB veya eşdeğer gelecek üretim GPU'su) | Tüm adaylar: `Illustrious XL` + çoklu ControlNet/IP-Adapter, `FLUX.1 [schnell]` (FP16/Q8), `Qwen-Image-Edit` (8-bit/4-bit) | VRAM: 16–24 GB, Sistem RAM: 32–64 GB | 60–100 GB | Yüksek çözünürlük (1024×1024+), toplu kare üretimi, yerel LoRA eğitimi ve 2D animasyon referans hattı için ideal. |
| **4. CPU / Offload Seçeneği** | GPU yok veya 4 GB VRAM aşımı (32 GB Sistem RAM) | `stable-diffusion.cpp` CPU veya `--offload-to-cpu` / `--clip-on-cpu` / `--vae-tiling` | VRAM: 0–4 GB, Sistem RAM: 12–24 GB | 10–20 GB | Üretim hızı düşüktür ancak 32 GB RAM sayesinde bellek yetersizliği (OOM) olmadan test ve acil yedek üretim mümkündür. |

---

## 5. Lisans Değerlendirmesi (Bileşen Bazlı)

ZEPICA'da bir üretim hattı tek bir dosyadan değil; taban model, VAE, text encoder, LoRA, IP-Adapter ve ControlNet ağırlıklarından oluşur. Her bileşenin lisansı ayrı değerlendirilmelidir:

| Bileşen | Lisans | Ticari Kullanım Durumu | ZEPICA Kararı |
| :--- | :--- | :--- | :--- |
| **Illustrious XL v2.0** (Taban Checkpoint) | **CreativeML Open RAIL-M** (`creativeml-openrail-m`) | İzinli (RAIL kullanım kısıtları geçerli; RAIL++-M'den farklıdır) | Birincil anime adayı; **kurulum öncesi resmî model kartı doğrulaması zorunlu** |
| **Animagine XL 4.0 / SDXL 1.0** (Taban & VAE) | **CreativeML Open RAIL++-M** | İzinli (RAIL kısıtları + türevde lisans devri) | Yedek/alternatif anime adayı |
| **FLUX.1 [schnell]** & **Qwen-Image / Edit** (orijinal) | **Apache 2.0** | Tam ticari kullanım serbest | Fotogerçekçi (`schnell`) ve yüksek VRAM düzenleme (`Qwen-Image-Edit`) için uygun |
| **Standart IP-Adapter (CLIP tabanlı, SDXL)** | Kod: **Apache 2.0**; ağırlıklar depo kartına tabi | Genellikle ticari kullanıma açık (ağırlık kartı doğrulanmalı) | Karakter/stil tutarlılığı için **ticari güvenli** aday; Illustrious XL v2.0 uyumu testle doğrulanmalı |
| **IP-Adapter-FaceID & InsightFace (`buffalo_l`/ArcFace)** | IP-Adapter kodu Apache 2.0; **FaceID ağırlıkları ve InsightFace modelleri Non-Commercial** | **Ticari kullanım YASAK** (ayrı InsightFace kurumsal lisansı gerekir) | **Varsayılan ticari ZEPICA profiline ALINMAZ** (`commercial_ok: false`) |
| **SDXL ControlNet (OpenPose / Canny / Depth / Lineart)** | Çoğunlukla **Apache 2.0** veya RAIL (yayımcıya göre değişir) | Yayımcı ağırlık lisansına bağlı | Her ControlNet dosyası model kayıt defterinde kendi lisansı ile takip edilmeli; Illustrious XL v2.0 uyumu test edilmeli |
| **Topluluk LoRA ve GGUF Kuantize Sürümler** | Yayımcıya göre değişken | Birçoğu non-commercial veya ek kısıtlı olabilir | Varsayılan katalogda yalnızca doğrulanmış ticari uyumlu dosyalar yer almalı |

- **Kritik Uyarılar:**
  1. `FLUX.1 [dev]` ticari olmayan (non-commercial) lisansa sahiptir; ZEPICA varsayılan kataloğuna **alınmamalıdır**.
  2. **ComfyUI (GPL-3.0):** ComfyUI opsiyonel harici bir worker süreci (HTTP API) olarak kullanılırsa ZEPICA'nın C++/Qt çekirdeğiyle ayrı süreç sınırında kalır; ancak ZEPICA kendi API/CLI/GUI katmanını ComfyUI'a bağlamamalıdır.

---

## 6. Önerilen Model ve Gerekçesi

ZEPICA'nın iki ana modu (`anime` ve `photorealistic`) ve karakter tutarlılığı / 2D animasyon hedefi için **tek model yerine modüler çift-model + iki katmanlı inference stratejisi** önerilir:

1. **Birincil Anime & Karakter Tasarımı Modeli:** **Illustrious XL v2.0** (`OnomaAIResearch/Illustrious-XL-v2.0`, CreativeML Open RAIL-M; kurulum öncesi kesin lisans doğrulaması zorunlu; alternatif/yedek: **Animagine XL 4.0**, CreativeML Open RAIL++-M)
   - **Gerekçe:** Anime karakter tasarımında çizgi kalitesi, stil tutarlılığı ve SDXL tabanlı **CLIP IP-Adapter Plus + ControlNet (OpenPose, Lineart, Depth) + Character LoRA** ekosistemiyle uyumluluğu güçlüdür. (Not: **IP-Adapter-FaceID**, InsightFace non-commercial lisansı nedeniyle ticari varsayılan hatta dahil edilmez; seçilen SDXL IP-Adapter ve ControlNet ağırlıklarının Illustrious XL v2.0 ile gerçek görsel uyumu kurulum sonrası testle doğrulanmalıdır.)
2. **Birincil Fotogerçekçi & Hızlı Genel Model:** **FLUX.1 [schnell]** (GGUF Q4_K_S / Q8_0 / FP8)
   - **Gerekçe:** Apache 2.0 lisansı, 1–4 adımda çok hızlı üretim ve ZEPICA'nın mevcut `photo-studio`, `photo-cinematic`, `photo-architectural` profilleriyle yüksek uyum.
3. **İkinci Aşama Görsel Düzenleme Modeli (Yüksek VRAM Üretim Makinesi İçin):** **Qwen-Image-Edit** (Apache 2.0)
   - **Gerekçe:** Maske çizmeden doğal dil ile görsel düzenleme ve varyasyon üretimi sağlar; 16–24 GB VRAM'li üretim GPU'su kesinleştiğinde opsiyonel düzenleme motoru olarak eklenebilir.
4. **Önerilen Inference Altyapısı (ZEPICA Bağımsızlığını Koruyarak):**
   - **Katman A (Hafif & Evrensel Yerel Motor):** `stable-diffusion.cpp` (Vulkan + CPU/offload). ZEPICA'nın kendi yönettiği yerel süreç/HTTP adaptörü arkasında çalışır. Mevcut RX 560D (4 GB) dev-pc'de Vulkan ile **deneysel smoke-test** hedefi olarak değerlendirilir (performans garantisi verilmez).
   - **Katman B (Gelişmiş Üretim Motoru):** ZEPICA'ya ait bağımsız Python/FastAPI worker (`diffusers` + PyTorch ROCm) veya isteğe bağlı arka uç olarak **headless ComfyUI API adaptörü** (IP-Adapter + ControlNet + LoRA grafikleri için). Kullanıcı ve ANCHA her zaman yalnızca ZEPICA'nın kendi API/CLI/GUI arayüzünü görür; ComfyUI asla kullanıcıya dayatılan bir arayüze dönüşmez.

---

## 7. Entegrasyon Planı (Bağımsız Ürün Mimarisi)

1. **Faz 1 — Sözleşme ve Yapılandırma Katmanı:**
   - `config/zepica.conf` okuyucusu ekle (`active_backend`, `model_dir`, `default_anime_model`, `default_photo_model`, `strict_mode`).
   - `GenerationRequest` ve `zethropol.zepica.ancha-job.v1` (veya `v2` geriye uyumlu) şemasına `taskType`, `modelId`, `initImagePath`, `maskImagePath`, `referenceImagePath`, `identityWeight`, `controlNetType`, `controlImagePath` alanlarını ekle.
2. **Faz 2 — Bağımsız Model Yöneticisi (`ZepicaModelManager`):**
   - Model kataloğu JSON'u (`id`, `family`, `license`, `commercial_ok`, `sha256`, `vram_min_gb`, `files[]`).
   - CLI komutları: `zethropol-zepica-cli --list-models`, `--verify-models`, `--model <id>`.
3. **Faz 3 — Yerel Inference Adaptörü (`sdcpp-vulkan` + `http-worker`):**
   - `ZepicaEngine` içine asenkron iş yürütme, ilerleme sinyali (`generationProgress(int step, int total)`) ve iptal desteği ekle.
   - İlk gerçek uçtan uca entegrasyonu `stable-diffusion.cpp` Vulkan adaptörü ile dev-pc'de doğrula.
4. **Faz 4 — Karakter Tutarlılığı ve 2D Animasyon Hazırlığı:**
   - Üretim GPU'su (12–24 GB AMD ROCm) üzerinde IP-Adapter + ControlNet (OpenPose/Lineart) destekli ZEPICA worker'ı devreye al.
   - Karakter profili (`character_id` → referans görseller + sabit stil/LoRA + seed) kavramını `ZepicaStore` içine ekle.
5. **Faz 5 — ANCHA İsteğe Bağlı Orkestrasyon Uyumu:**
   - ANCHA'nın mevcut `zethropol.zepica.ancha-job.v1` çağrıları kırılmadan çalışmaya devam eder; yeni alanlar opsiyonel olur.

---

## 8. Test ve Kabul Kriterleri

- **Birim ve Sözleşme Testleri:** Mevcut `zepica_core_test` ve `zepica_qml_smoke_test` %100 geçmeye devam etmeli; yeni istek alanları ve `strict_mode` (sessiz fallback kapalıyken net hata) için birim testleri eklenmeli.
- **Dev-PC (RX 560D / 4 GB VRAM) Smoke Testi:** `stable-diffusion.cpp` Vulkan backend'i ile kuantize (Q4) modelden en az 512×512 gerçek PNG üretimi, SHA-256 doğrulaması ve `history.json` kaydı başarıyla tamamlanmalı.
- **Bağımsızlık Testi:** ANCHA servisi tamamen kapalıyken `zethropol-zepica-cli` ve `zethropol-zepica` GUI tek başına model listeleyip görsel üretebilmeli.
- **ANCHA Entegrasyon Testi:** `zethropol-zepica-cli --ancha-job <envelope.json>` çağrısı gerçek modelle PNG üretip geçerli JSON zarfı döndürmeli.
- **Karakter Tutarlılığı Testi (Orta/Üretim GPU):** Aynı referans karakter görseli ile 3 farklı pozda (ControlNet OpenPose) üretilen görsellerde yüz/saç/kıyafet kimliği tutarlı kalmalı.
- **Lisans & Güvenlik Doğrulaması:** Model kayıt defterinde `commercial_ok: false` işaretli hiçbir model varsayılan profil olarak seçilememeli; indirilen tüm ağırlıklar SHA-256 doğrulamasından geçmeli.
