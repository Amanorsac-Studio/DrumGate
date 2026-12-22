#pragma once
#include "Processor.h"

// A looping recording for the standalone application. Files are opened on the
// message thread and played on the audio thread.
class Recording
{
public:
    Recording() { formats.registerBasicFormats(); }

    // Empty on success, otherwise a message for the person using it.
    String open (const File& f)
    {
        std::unique_ptr<AudioFormatReader> reader (formats.createReaderFor (f));
        if (reader == nullptr || reader->numChannels < 1 || reader->sampleRate <= 0 || reader->lengthInSamples < 8) return "That file is not audio this app can read. Try a WAV, AIFF, FLAC or MP3.";
        const int channels = (int) jmin (2u, reader->numChannels), frames = (int) jmin (reader->lengthInSamples, (int64) (reader->sampleRate * 600));
        auto next = std::make_shared<Clip>(); next->rate = reader->sampleRate; next->audio.setSize (2, frames);
        AudioBuffer<float> target (next->audio.getArrayOfWritePointers(), channels, frames);
        if (! reader->read (&target, 0, frames, 0, true, channels > 1)) return "That file could not be read all the way through. Export it again and retry.";
        if (channels == 1) next->audio.copyFrom (1, 0, next->audio, 0, 0, frames);
        { const SpinLock::ScopedLockType sl (lock); std::swap (clip, next); position = 0; }
        opened = f; playing = true; return {};
    }

    File file() const { return opened; }
    void setPlaying (bool b) { if (b) position = 0; playing = b; }
    bool isPlaying() const { return playing; }

    void render (AudioBuffer<float>& out, int n, double deviceRate)
    {
        // If a file is being swapped in, this block is silent rather than late.
        const SpinLock::ScopedTryLockType sl (lock); if (! playing || ! sl.isLocked() || clip == nullptr) return;
        const int length = clip->audio.getNumSamples(); const double step = clip->rate / deviceRate; double at = position;
        for (int i = 0; i < n; ++i)
        {
            const int k = (int) at; const float f = (float) (at - k);
            for (int c = 0; c < 2; ++c)
            {
                const float* s = clip->audio.getReadPointer (c); auto get = [&] (int j) { return s[(j + length) % length]; };
                const float a = get (k - 1), b = get (k), d = get (k + 1), e = get (k + 2);
                out.setSample (c, i, b + 0.5f * f * (d - a + f * (2 * a - 5 * b + 4 * d - e + f * (3 * (b - d) + e - a))));
            }
            at = std::fmod (at + step, (double) length);
        }
        position = at;
    }

private:
    struct Clip { AudioBuffer<float> audio; double rate = 44100; };
    AudioFormatManager formats; SpinLock lock; std::shared_ptr<Clip> clip; File opened;
    std::atomic<bool> playing { false }; std::atomic<double> position { 0 };
};
