.pragma library

var LANGUAGES = [
    { code: "auto",  label: "Otomatik",  shortLabel: "OTO", locale: "" },
    { code: "tr",    label: "Türkçe",    shortLabel: "TR",  locale: "tr_TR" },
    { code: "en",    label: "İngilizce", shortLabel: "EN",  locale: "en_US" },
    { code: "de",    label: "Almanca",   shortLabel: "DE",  locale: "de_DE" },
    { code: "fr",    label: "Fransızca", shortLabel: "FR",  locale: "fr_FR" },
    { code: "es",    label: "İspanyolca",shortLabel: "ES",  locale: "es_ES" },
    { code: "it",    label: "İtalyanca", shortLabel: "IT",  locale: "it_IT" },
    { code: "ru",    label: "Rusça",     shortLabel: "RU",  locale: "ru_RU" },
    { code: "ar",    label: "Arapça",    shortLabel: "AR",  locale: "ar_SA" },
    { code: "ja",    label: "Japonca",   shortLabel: "JA",  locale: "ja_JP" },
    { code: "ko",    label: "Korece",    shortLabel: "KO",  locale: "ko_KR" },
    { code: "zh-CN", label: "Çince",     shortLabel: "ZH",  locale: "zh_CN" },
    { code: "pt",    label: "Portekizce",shortLabel: "PT",  locale: "pt_PT" },
    { code: "nl",    label: "Felemenkçe",shortLabel: "NL",  locale: "nl_NL" }
];

function targetLanguages() {
    var list = [];
    for (var i = 0; i < LANGUAGES.length; i++) {
        if (LANGUAGES[i].code !== "auto") {
            list.push(LANGUAGES[i]);
        }
    }
    return list;
}

function findLanguage(code) {
    if (!code) return null;
    var normalized = String(code).toLowerCase();
    for (var i = 0; i < LANGUAGES.length; i++) {
        if (LANGUAGES[i].code.toLowerCase() === normalized) {
            return LANGUAGES[i];
        }
    }
    var base = normalized.split("-")[0].split("_")[0];
    for (var j = 0; j < LANGUAGES.length; j++) {
        if (LANGUAGES[j].code.toLowerCase() === base) {
            return LANGUAGES[j];
        }
    }
    return null;
}

function languageLabel(code) {
    var lang = findLanguage(code);
    return lang ? lang.label : (code ? String(code).toUpperCase() : "");
}

function languageLocale(code) {
    var lang = findLanguage(code);
    return lang && lang.locale ? lang.locale : "en_US";
}

function parseLibreTranslateResponse(jsonText) {
    var data = JSON.parse(jsonText);
    if (!data || typeof data.translatedText !== "string") {
        throw new Error("Geçersiz yerel çeviri yanıtı");
    }
    var detected = "";
    if (data.detectedLanguage && typeof data.detectedLanguage.language === "string") {
        detected = data.detectedLanguage.language;
    }
    return {
        translatedText: data.translatedText,
        detectedLang: detected
    };
}

function parseGoogleTranslateResponse(jsonText) {
    var data = JSON.parse(jsonText);
    if (!Array.isArray(data) || !Array.isArray(data[0])) {
        throw new Error("Geçersiz Google çeviri yanıtı");
    }
    var parts = [];
    for (var i = 0; i < data[0].length; i++) {
        var seg = data[0][i];
        if (Array.isArray(seg) && typeof seg[0] === "string") {
            parts.push(seg[0]);
        }
    }
    var detected = (typeof data[2] === "string") ? data[2] : "";
    return {
        translatedText: parts.join(""),
        detectedLang: detected
    };
}

function parseMyMemoryResponse(jsonText) {
    var data = JSON.parse(jsonText);
    if (!data || !data.responseData || typeof data.responseData.translatedText !== "string") {
        throw new Error("Geçersiz MyMemory çeviri yanıtı");
    }
    return {
        translatedText: data.responseData.translatedText,
        detectedLang: ""
    };
}

function requestLocal(endpoint, text, sourceLang, targetLang, timeoutMs, onSuccess, onFailure) {
    var xhr = new XMLHttpRequest();
    var settled = false;

    function fail(reason) {
        if (settled) return;
        settled = true;
        onFailure(reason);
    }

    xhr.onreadystatechange = function() {
        if (xhr.readyState !== XMLHttpRequest.DONE || settled) return;
        if (xhr.status >= 200 && xhr.status < 300) {
            try {
                var parsed = parseLibreTranslateResponse(xhr.responseText);
                settled = true;
                onSuccess({
                    ok: true,
                    translatedText: parsed.translatedText,
                    detectedLang: parsed.detectedLang,
                    engine: "local",
                    error: ""
                });
            } catch (e) {
                fail("Yerel yanıt ayrıştırılamadı: " + e.message);
            }
        } else {
            fail("Yerel servis HTTP " + xhr.status);
        }
    };

    xhr.onerror = function() { fail("Yerel servise bağlanılamadı"); };
    xhr.ontimeout = function() { fail("Yerel servis zaman aşımına uğradı"); };

    try {
        xhr.open("POST", endpoint, true);
        xhr.timeout = Math.max(400, timeoutMs || 1500);
        xhr.setRequestHeader("Content-Type", "application/json");
        xhr.send(JSON.stringify({
            q: text,
            source: sourceLang || "auto",
            target: targetLang || "tr",
            format: "text"
        }));
    } catch (e) {
        fail("Yerel istek başlatılamadı: " + e.message);
    }
}

function requestGoogle(text, sourceLang, targetLang, onSuccess, onFailure) {
    var xhr = new XMLHttpRequest();
    var sl = encodeURIComponent(sourceLang || "auto");
    var tl = encodeURIComponent(targetLang || "tr");
    var q = encodeURIComponent(text);
    var url = "https://translate.googleapis.com/translate_a/single?client=gtx&sl=" + sl + "&tl=" + tl + "&dt=t&q=" + q;

    xhr.onreadystatechange = function() {
        if (xhr.readyState !== XMLHttpRequest.DONE) return;
        if (xhr.status >= 200 && xhr.status < 300) {
            try {
                var parsed = parseGoogleTranslateResponse(xhr.responseText);
                onSuccess({
                    ok: true,
                    translatedText: parsed.translatedText,
                    detectedLang: parsed.detectedLang,
                    engine: "online-google",
                    error: ""
                });
            } catch (e) {
                onFailure("Çevrimiçi yanıt ayrıştırılamadı");
            }
        } else {
            onFailure("Google API HTTP " + xhr.status);
        }
    };

    xhr.onerror = function() { onFailure("Ağ bağlantısı hatası"); };
    xhr.ontimeout = function() { onFailure("Çevrimiçi istek zaman aşımı"); };

    try {
        xhr.open("GET", url, true);
        xhr.timeout = 8000;
        xhr.send();
    } catch (e) {
        onFailure("Çevrimiçi istek başlatılamadı");
    }
}

function requestMyMemory(text, sourceLang, targetLang, onSuccess, onFailure) {
    var xhr = new XMLHttpRequest();
    var sl = (sourceLang && sourceLang !== "auto") ? sourceLang : "en";
    var tl = targetLang || "tr";
    var url = "https://api.mymemory.translated.net/get?q=" + encodeURIComponent(text) +
              "&langpair=" + encodeURIComponent(sl + "|" + tl);

    xhr.onreadystatechange = function() {
        if (xhr.readyState !== XMLHttpRequest.DONE) return;
        if (xhr.status >= 200 && xhr.status < 300) {
            try {
                var parsed = parseMyMemoryResponse(xhr.responseText);
                onSuccess({
                    ok: true,
                    translatedText: parsed.translatedText,
                    detectedLang: parsed.detectedLang,
                    engine: "online-mymemory",
                    error: ""
                });
            } catch (e) {
                onFailure("Yedek API yanıtı geçersiz");
            }
        } else {
            onFailure("MyMemory HTTP " + xhr.status);
        }
    };

    xhr.onerror = function() { onFailure("Yedek API bağlantı hatası"); };
    xhr.ontimeout = function() { onFailure("Yedek API zaman aşımı"); };

    try {
        xhr.open("GET", url, true);
        xhr.timeout = 8000;
        xhr.send();
    } catch (e) {
        onFailure("Yedek API başlatılamadı");
    }
}

function translateHybrid(opts, callback) {
    var text = (opts.text || "").trim();
    if (text.length === 0) {
        callback({ ok: false, translatedText: "", detectedLang: "", engine: "", error: "Çevrilecek metin boş" });
        return;
    }

    var sourceLang = opts.sourceLang || "auto";
    var targetLang = opts.targetLang || "tr";
    var preferLocal = opts.preferLocal !== false;
    var localEndpoint = (opts.localEndpoint || "").trim();
    var localTimeoutMs = opts.localTimeoutMs || 1500;

    function runOnlineFallback() {
        requestGoogle(text, sourceLang, targetLang, callback, function(googleErr) {
            requestMyMemory(text, sourceLang, targetLang, callback, function(mmErr) {
                callback({
                    ok: false,
                    translatedText: "",
                    detectedLang: "",
                    engine: "",
                    error: "Çeviri başarısız (" + googleErr + " / " + mmErr + ")"
                });
            });
        });
    }

    if (preferLocal && localEndpoint.length > 0) {
        requestLocal(localEndpoint, text, sourceLang, targetLang, localTimeoutMs, callback, function() {
            runOnlineFallback();
        });
    } else {
        runOnlineFallback();
    }
}
