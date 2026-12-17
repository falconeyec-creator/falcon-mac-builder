#pragma once

/*
    Falcon Eye Corporation / Panchathurya 3 — Falcon Access License Client.
    Compatible with Falcon Access (C:\ProgramData\FalconEye\<ProductID>.lic + machine.id).
*/

#include <juce_core/juce_core.h>
#include <juce_cryptography/juce_cryptography.h>
#include <juce_gui_basics/juce_gui_basics.h>

namespace panchathurya
{

class LicenseManager
{
public:
    LicenseManager(juce::String productId, juce::String serverUrl)
        : product(std::move(productId)), url(std::move(serverUrl)) {}

    void configure(juce::String productId, juce::String serverUrl)
    {
        if (productId.isNotEmpty()) product = std::move(productId);
        if (serverUrl.isNotEmpty()) url = std::move(serverUrl);
    }

    const juce::String& getProductId() const noexcept { return product; }

    static juce::String getMachineId()
    {
        auto shared = machineIdFile();
        auto user   = userMachineIdFile();

        for (const auto& f : { shared, user })
            if (f.existsAsFile())
            {
                auto v = f.loadFileAsString().trim();
                if (v.length() >= 32)
                    return v;
            }

        auto id = juce::SHA256(juce::SystemStats::getUniqueDeviceID().toUTF8()).toHexString();
        for (const auto& f : { shared, user })
        {
            f.getParentDirectory().createDirectory();
            f.replaceWithText(id);
        }
        return id;
    }

    static juce::File machineIdFile()
    {
        return juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory)
                   .getChildFile("FalconEye").getChildFile("machine.id");
    }

    static juce::File userMachineIdFile()
    {
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("FalconEye").getChildFile("machine.id");
    }

    juce::File licenseFile() const
    {
        return juce::File::getSpecialLocation(juce::File::commonApplicationDataDirectory)
                   .getChildFile("FalconEye").getChildFile(product + ".lic");
    }

    juce::File legacyUserLicenseFile() const
    {
        return juce::File::getSpecialLocation(juce::File::userApplicationDataDirectory)
                   .getChildFile("FalconEye").getChildFile(product + ".lic");
    }

    bool isActivated() const
    {
        auto state = readLicenseFile();
        const bool valid = state.isObject()
            && state["machineId"].toString() == getMachineId()
            && state["product"].toString() == product
            && state["token"].toString().isNotEmpty();

        if (valid && !licenseFile().existsAsFile())
            writeLicenseFile(state);

        return valid;
    }

    juce::String getStoredKey() const { return readLicenseFile()["key"].toString(); }

    bool activateKey(const juce::String& email, const juce::String& key, juce::String& outMsg)
    {
        if (key.trim().isEmpty()) { outMsg = "Please enter a valid license key."; return false; }
        if (url.isEmpty()) { outMsg = "License server URL not configured. Open Falcon Access app."; return false; }

        juce::DynamicObject::Ptr req = new juce::DynamicObject();
        req->setProperty("action", "lic.activate");
        req->setProperty("email", email.trim());
        req->setProperty("key", key.trim());
        req->setProperty("machineId", getMachineId());
        req->setProperty("product", product);

        auto response = postJson(juce::JSON::toString(juce::var(req.get())));
        if (!response.isObject()) { outMsg = "Could not reach Falcon Access server."; return false; }
        if (!static_cast<bool>(response["ok"]))
        {
            outMsg = errorMessage(response["error"].toString());
            return false;
        }
        juce::DynamicObject::Ptr lic = new juce::DynamicObject();
        lic->setProperty("product", product);
        lic->setProperty("machineId", getMachineId());
        lic->setProperty("key", key.trim());
        lic->setProperty("email", email.trim());
        lic->setProperty("token", response["token"].toString().isNotEmpty() ? response["token"].toString() : "activated");
        writeLicenseFile(juce::var(lic.get()));
        outMsg = "Activated!";
        return true;
    }

    void revalidate(std::function<void(juce::String reason)> onKilled = {})
    {
        if (!isActivated() || url.isEmpty())
            return;

        juce::DynamicObject::Ptr req = new juce::DynamicObject();
        req->setProperty("action", "lic.validate");
        req->setProperty("key", getStoredKey());
        req->setProperty("machineId", getMachineId());
        req->setProperty("product", product);

        auto response = postJson(juce::JSON::toString(juce::var(req.get())));
        if (!response.isObject() || static_cast<bool>(response["ok"]))
            return;

        const auto err = response["error"].toString();
        const bool fatal = err == "revoked" || err == "disabled" || err == "locked"
                        || err == "invalid_key" || err == "not_valid_here"
                        || err == "wrong_product" || err == "account_blocked";
        if (!fatal)
            return;

        licenseFile().deleteFile();
        legacyUserLicenseFile().deleteFile();

        if (onKilled)
        {
            const auto msg = errorMessage(err);
            juce::MessageManager::callAsync([onKilled, msg] { onKilled(msg); });
        }
    }

private:
    juce::String product, url;

    static juce::String errorMessage(const juce::String& code)
    {
        if (code == "invalid_key")            return "That license key was not recognised.";
        if (code == "wrong_product")          return "This key belongs to a different product.";
        if (code == "revoked")                return "This license has been REVOKED. Contact Falcon Eye Music.";
        if (code == "disabled")               return "This license has been disabled. Contact Falcon Eye Music.";
        if (code == "locked")                 return "This license is LOCKED. Contact Falcon Eye Music to unlock it.";
        if (code == "not_valid_here")         return "Not activated on this computer. Open Falcon Access to activate.";
        if (code == "machine_limit_reached")  return "Maximum computers reached. Manage devices in Falcon Access.";
        if (code == "account_blocked")        return "Account suspended. Contact Falcon Eye Music support.";
        return "Activation failed: " + code;
    }

    juce::var postJson(const juce::String& body) const
    {
        juce::WebInputStream stream(juce::URL(url).withPOSTData(body), true);
        stream.withExtraHeaders("Content-Type: application/json")
              .withConnectionTimeout(10000)
              .withNumRedirectsToFollow(0);

        if (!stream.connect(nullptr))
            return {};

        const int status = stream.getStatusCode();
        if (status >= 300 && status < 400)
        {
            auto location = stream.getResponseHeaders()["Location"];
            if (location.isEmpty())
                return {};
            auto redirected = juce::URL(location).createInputStream(
                juce::URL::InputStreamOptions(juce::URL::ParameterHandling::inAddress)
                    .withConnectionTimeoutMs(10000));
            if (redirected == nullptr)
                return {};
            return juce::JSON::parse(redirected->readEntireStreamAsString());
        }

        return juce::JSON::parse(stream.readEntireStreamAsString());
    }

    static juce::String xorScramble(const juce::String& in)
    {
        const char pad[] = "FalconEye.Licensing.v1";
        juce::MemoryBlock mb(in.toRawUTF8(), in.getNumBytesAsUTF8());
        auto* data = static_cast<char*>(mb.getData());
        for (size_t i = 0; i < mb.getSize(); ++i)
            data[i] ^= pad[i % (sizeof(pad) - 1)];
        return mb.toBase64Encoding();
    }

    static juce::String xorUnscramble(const juce::String& in)
    {
        juce::MemoryBlock mb;
        if (!mb.fromBase64Encoding(in))
            return {};
        auto* data = static_cast<char*>(mb.getData());
        const char pad[] = "FalconEye.Licensing.v1";
        for (size_t i = 0; i < mb.getSize(); ++i)
            data[i] ^= pad[i % (sizeof(pad) - 1)];
        return mb.toString();
    }

    juce::var readLicenseFile() const
    {
        for (const auto& f : { licenseFile(), legacyUserLicenseFile() })
            if (f.existsAsFile())
            {
                auto v = juce::JSON::parse(xorUnscramble(f.loadFileAsString()));
                if (v.isObject())
                    return v;
            }
        return {};
    }

    void writeLicenseFile(const juce::var& v) const
    {
        const auto text = xorScramble(juce::JSON::toString(v));
        auto target = licenseFile();
        target.getParentDirectory().createDirectory();
        if (target.replaceWithText(text))
            return;
        auto fallback = legacyUserLicenseFile();
        fallback.getParentDirectory().createDirectory();
        fallback.replaceWithText(text);
    }
};

class ActivationOverlay : public juce::Component,
                          private juce::Timer
{
public:
    ActivationOverlay(LicenseManager& lm, std::function<void()> onActivatedFn)
        : licenses(lm), onActivated(std::move(onActivatedFn))
    {
        setOpaque(true);
        startTimer(1500);
    }

    void setStatusText(const juce::String& text)
    {
        statusText = text;
        repaint();
    }

    void paint(juce::Graphics& g) override
    {
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xff0b0e14), 0.0f, 0.0f,
                                               juce::Colour(0xff141a26), 0.0f, static_cast<float>(getHeight()), false));
        g.fillRect(getLocalBounds());

        auto b = getLocalBounds().toFloat();
        auto card = juce::Rectangle<float>(juce::jmin(420.0f, b.getWidth() - 48.0f),
                                           juce::jmin(240.0f, b.getHeight() - 48.0f)).withCentre(b.getCentre());

        juce::DropShadow(juce::Colour::fromRGBA(0, 0, 0, 140), 32, { 0, 12 }).drawForRectangle(g, card.toNearestInt());

        g.setColour(juce::Colour(0xff141a26));
        g.fillRoundedRectangle(card, 16.0f);
        g.setColour(juce::Colour(0xffe4b448).withAlpha(0.55f));
        g.drawRoundedRectangle(card, 16.0f, 1.2f);

        auto badge = juce::Rectangle<float>(54.0f, 54.0f).withCentre({ card.getCentreX(), card.getY() });
        g.setGradientFill(juce::ColourGradient(juce::Colour(0xffffd878), badge.getX(), badge.getY(),
                                               juce::Colour(0xffe4b448), badge.getRight(), badge.getBottom(), false));
        g.fillEllipse(badge);

        auto lock = badge.reduced(17.0f);
        juce::Path shackle;
        shackle.addArc(lock.getX() + 2.0f, lock.getY(), lock.getWidth() - 4.0f, lock.getWidth() - 4.0f,
                       juce::MathConstants<float>::pi, juce::MathConstants<float>::twoPi, true);
        g.setColour(juce::Colour(0xff14100a));
        g.strokePath(shackle, juce::PathStrokeType(2.2f));
        g.fillRoundedRectangle(lock.getX(), lock.getCentreY() - 1.0f, lock.getWidth(), lock.getHeight() * 0.6f, 2.5f);

        auto textArea = card.reduced(26.0f);
        textArea.removeFromTop(32.0f);

        g.setColour(juce::Colour(0xffeef1f7));
        g.setFont(juce::Font(juce::FontOptions(19.0f, juce::Font::bold)));
        g.drawText("ACTIVATE VIA FALCON ACCESS", textArea.removeFromTop(30.0f), juce::Justification::centred);

        g.setColour(statusText.isEmpty() ? juce::Colour(0xff9aa1ad) : juce::Colour(0xffffd878));
        g.setFont(juce::Font(juce::FontOptions(13.0f)));
        g.drawFittedText(statusText.isEmpty()
                            ? ("Open FALCON ACCESS, sign in, and activate:\nProduct ID: " + licenses.getProductId()
                               + "\n\nThis plugin unlocks automatically once activated.")
                            : statusText,
                         textArea.reduced(8.0f, 4.0f).toNearestInt(),
                         juce::Justification::centred, 5);
    }

private:
    void timerCallback() override
    {
        if (licenses.isActivated())
        {
            stopTimer();
            setVisible(false);
            if (onActivated)
                onActivated();
        }
    }

    LicenseManager& licenses;
    std::function<void()> onActivated;
    juce::String statusText;
};

class LicenseWatchdog : private juce::Timer,
                        private juce::Thread
{
public:
    LicenseWatchdog(LicenseManager& lm,
                    std::function<void(juce::String reason)> onKilledFn,
                    int intervalMinutes = 5)
        : juce::Thread("FalconWatchdog"),
          licenses(lm), onKilled(std::move(onKilledFn))
    {
        startTimer(juce::jmax(1, intervalMinutes) * 60 * 1000);
        startThread();
    }

    ~LicenseWatchdog() override
    {
        stopTimer();
        stopThread(12000);
    }

private:
    void timerCallback() override
    {
        if (!isThreadRunning())
            startThread();
    }

    void run() override
    {
        licenses.revalidate(onKilled);
    }

    LicenseManager& licenses;
    std::function<void(juce::String)> onKilled;
};

} // namespace panchathurya
