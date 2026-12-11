#include "LicenseManager.h"
#include <juce_cryptography/juce_cryptography.h>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <wincrypt.h>
#endif

namespace
{
class LambdaLicenseJob final : public juce::ThreadPoolJob
{
public:
    explicit LambdaLicenseJob (std::function<void()> fn) : ThreadPoolJob ("MixAura license request"), job (std::move (fn)) {}
    JobStatus runJob() override { job(); return jobHasFinished; }
private:
    std::function<void()> job;
};

const juce::String apiUrl = "https://jnsz5sed4b.zite.so/api/license.json";

juce::var makePayload (std::initializer_list<std::pair<juce::String, juce::var>> values)
{
    auto object = new juce::DynamicObject();
    for (const auto& item : values) object->setProperty (item.first, item.second);
    return juce::var (object);
}

bool getOk (const juce::var& response)
{
    return response.isObject() && (bool) response.getProperty ("ok", false);
}
}

LicenseManager::LicenseManager()
{
    dataDirectory = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("MixAura");
    dataDirectory.createDirectory();
    activationFile = dataDirectory.getChildFile ("license.bin");
    deviceFile = dataDirectory.getChildFile ("device.id");
    deviceId = getDeviceId();
    setStatus ("Licença ainda não ativada.");
    CachedActivation cached;
    if (loadActivation (cached))
    {
        active.store (cached.validatedAtMs > 0 && juce::Time::getCurrentTime().toMilliseconds() - cached.validatedAtMs < juce::RelativeTime::days (1).inMilliseconds());
        setStatus (active.load() ? "Licença salva. Verificando ativação online..." : "Verifique sua licença para continuar.");
    }
}

LicenseManager::~LicenseManager()
{
    pool.removeAllJobs (true, 5000);
}

juce::String LicenseManager::getStatus() const
{
    const juce::ScopedLock lock (statusLock);
    return status;
}

void LicenseManager::setStatus (const juce::String& message)
{
    const juce::ScopedLock lock (statusLock);
    status = message;
}

juce::String LicenseManager::getDeviceId()
{
    const auto hardwareId = juce::SystemStats::getUniqueDeviceID().trim();
    if (hardwareId.isEmpty()) return {};
    const auto fingerprint = "com.pflestudio.mixaura:" + hardwareId;
    return juce::SHA256 (fingerprint.toRawUTF8(), (size_t) fingerprint.getNumBytesAsUTF8()).toHexString();
}

void LicenseManager::runAsync (std::function<void()> job)
{
    pool.addJob (new LambdaLicenseJob (std::move (job)), true);
}

juce::var LicenseManager::postJson (const juce::var& payload, bool& networkError)
{
    networkError = false;
    const auto body = juce::JSON::toString (payload);
    juce::URL url (apiUrl);
    url = url.withPOSTData (body);
    const auto options = juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
                            .withConnectionTimeoutMs (9000)
                            .withHttpRequestCmd ("POST")
                            .withExtraHeaders ("Content-Type: application/json\r\nAccept: application/json\r\n");
    std::unique_ptr<juce::InputStream> stream (url.createInputStream (options));
    if (stream == nullptr)
    {
        networkError = true;
        return {};
    }
    const auto response = juce::JSON::parse (stream->readEntireStreamAsString());
    if (! response.isObject()) networkError = true;
    return response;
}

bool LicenseManager::saveActivation (const CachedActivation& cached)
{
    auto object = new juce::DynamicObject();
    object->setProperty ("email", cached.email);
    object->setProperty ("token", cached.token);
    object->setProperty ("type", cached.type);
    object->setProperty ("validatedAtMs", (double) cached.validatedAtMs);
    const auto json = juce::JSON::toString (juce::var (object));
    juce::MemoryBlock plain;
    plain.append (json.toRawUTF8(), (size_t) json.getNumBytesAsUTF8());
#if JUCE_WINDOWS
    DATA_BLOB input { (DWORD) plain.getSize(), static_cast<BYTE*> (plain.getData()) }, output {};
    if (! CryptProtectData (&input, L"MixAura license", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
        return false;
    const bool saved = activationFile.replaceWithData (output.pbData, output.cbData);
    if (output.pbData != nullptr) LocalFree (output.pbData);
    return saved;
#else
    return activationFile.replaceWithText (json);
#endif
}

bool LicenseManager::loadActivation (CachedActivation& cached)
{
    if (! activationFile.existsAsFile()) return false;
#if JUCE_WINDOWS
    juce::MemoryBlock encrypted;
    if (! activationFile.loadFileAsData (encrypted)) return false;
    DATA_BLOB input { (DWORD) encrypted.getSize(), static_cast<BYTE*> (encrypted.getData()) }, output {};
    if (! CryptUnprotectData (&input, nullptr, nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &output))
        return false;
    const auto json = juce::String::fromUTF8 (reinterpret_cast<const char*> (output.pbData), (int) output.cbData);
    if (output.pbData != nullptr) LocalFree (output.pbData);
#else
    const auto json = activationFile.loadFileAsString();
#endif
    const auto parsed = juce::JSON::parse (json);
    if (! parsed.isObject()) return false;
    cached.email = parsed.getProperty ("email", {}).toString();
    cached.token = parsed.getProperty ("token", {}).toString();
    cached.type = parsed.getProperty ("type", "buyer").toString();
    cached.validatedAtMs = (juce::int64) (double) parsed.getProperty ("validatedAtMs", 0.0);
    return cached.email.isNotEmpty() && cached.token.isNotEmpty();
}

void LicenseManager::requestCode (juce::String email)
{
    if (deviceId.isEmpty()) { setStatus ("Não foi possível identificar este computador para solicitar a ativação."); return; }
    if (email.trim().isEmpty() || ! email.contains ("@")) { setStatus ("Informe um endereço Gmail válido."); return; }
    if (busy.exchange (true)) return;
    setStatus ("Enviando solicitação de ativação...");
    runAsync ([this, email = email.trim().toLowerCase()] {
        bool networkError = false;
        const auto response = postJson (makePayload ({ { "action", "request" }, { "productId", "mixaura-autotune" }, { "email", email }, { "deviceId", deviceId } }), networkError);
        if (getOk (response))
        {
            if ((bool) response.getProperty ("activated", false) && response.getProperty ("token", {}).toString().isNotEmpty())
            {
                CachedActivation cached { email, response.getProperty ("token", {}).toString(), "buyer", juce::Time::getCurrentTime().toMilliseconds() };
                saveActivation (cached);
                active.store (true);
                setStatus ("MixAura ativado para " + email + ".");
            }
            else
                setStatus ("Solicitação enviada para " + email + ". Aguarde a aprovação do proprietário e clique novamente para ativar.");
        }
        else setStatus (networkError ? "Sem conexão com o servidor de licenças." : response.getProperty ("error", "Não foi possível solicitar a ativação.").toString());
        busy.store (false);
    });
}

void LicenseManager::checkBuyerCode (juce::String email, juce::String code)
{
    if (deviceId.isEmpty()) { setStatus ("Não foi possível identificar este computador para testar a chave."); return; }
    if (busy.exchange (true)) return;
    setStatus ("Consultando a chave no servidor — sem ativá-la...");
    runAsync ([this, email = email.trim().toLowerCase(), code = code.trim().toUpperCase()] {
        bool networkError = false;
        const auto response = postJson (makePayload ({ { "action", "check" }, { "productId", "mixaura-autotune" }, { "email", email }, { "code", code }, { "deviceId", deviceId } }), networkError);
        if (getOk (response))
            setStatus (response.getProperty ("message", "Chave válida.").toString());
        else
            setStatus (networkError ? "Sem conexão com o servidor de licenças." : response.getProperty ("error", "Chave recusada pelo servidor.").toString());
        busy.store (false);
    });
}

void LicenseManager::activateBuyer (juce::String email, juce::String code)
{
    if (deviceId.isEmpty()) { setStatus ("Não foi possível identificar este computador para vincular a licença."); return; }
    if (busy.exchange (true)) return;
    setStatus ("Ativando licença...");
    runAsync ([this, email = email.trim().toLowerCase(), code = code.trim().toUpperCase()] {
        bool networkError = false;
        const auto response = postJson (makePayload ({ { "action", "activate" }, { "productId", "mixaura-autotune" }, { "email", email }, { "code", code }, { "deviceId", deviceId } }), networkError);
        if (getOk (response))
        {
            CachedActivation cached { email, response.getProperty ("token", {}).toString(), "buyer", juce::Time::getCurrentTime().toMilliseconds() };
            saveActivation (cached);
            active.store (true);
            setStatus ("Licença MixAura ativada neste computador.");
        }
        else setStatus (networkError ? "Sem conexão com o servidor de licenças." : response.getProperty ("error", "Falha na ativação.").toString());
        busy.store (false);
    });
}

void LicenseManager::validateCached()
{
    if (deviceId.isEmpty()) { active.store (false); setStatus ("Não foi possível identificar este computador para validar a licença."); return; }
    const auto nowMs = juce::Time::getCurrentTime().toMilliseconds();
    auto lastAttempt = lastValidationAttemptMs.load();
    if (nowMs - lastAttempt < juce::RelativeTime::seconds (300).inMilliseconds()) return;
    if (! lastValidationAttemptMs.compare_exchange_strong (lastAttempt, nowMs)) return;
    if (busy.exchange (true)) return;
    CachedActivation cached;
    if (! loadActivation (cached))
    {
        busy.store (false);
        active.store (false);
        return;
    }
    runAsync ([this, cached] {
        bool networkError = false;
        const auto response = postJson (makePayload ({ { "action", "validate" }, { "productId", "mixaura-autotune" }, { "email", cached.email }, { "token", cached.token }, { "deviceId", deviceId } }), networkError);
        if (getOk (response))
        {
            auto updated = cached;
            updated.validatedAtMs = juce::Time::getCurrentTime().toMilliseconds();
            saveActivation (updated);
            active.store (true);
            setStatus ("Licença ativa.");
        }
        else if (networkError && cached.validatedAtMs > 0
                 && juce::Time::getCurrentTime().toMilliseconds() - cached.validatedAtMs < juce::RelativeTime::days (1).inMilliseconds())
        {
            active.store (true);
            setStatus ("Modo offline temporário — a licença será revalidada quando houver conexão.");
        }
        else
        {
            active.store (false);
            activationFile.deleteFile();
            setStatus (response.isObject() ? response.getProperty ("error", "Licença inválida.").toString() : "Não foi possível validar a licença.");
        }
        busy.store (false);
    });
}
