// DLSoundGenerator: writes the sound effects from the rom's own code, in the format a port asks for.
// the CoCo emulator plays chamber 0 from a script and logs the DAC, and each sound is cut from the
// frames of the steps that make it

#include "coco_machine.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <vector>

extern "C"
{
#include "dl_sound.h"
}

#define NO_SOUND 0xff

#define UNITS_PER_DAC_LEVEL 1.4 // in 8 bit units. as loud as the old recordings
#define UNSIGNED_8BIT_SILENCE 128
#define UNITS_8BIT_TO_16BIT 256
#define SIGNED_8BIT_MINIMUM -128L
#define SIGNED_8BIT_MAXIMUM 127L
#define SIGNED_16BIT_MINIMUM -32768L
#define SIGNED_16BIT_MAXIMUM 32767L

#define MINIMUM_SAMPLE_RATE 1000
#define MAXIMUM_SAMPLE_RATE 192000

#define WAV_HEADER_SIZE 44
#define WAV_SAMPLER_CHUNK_SIZE 60 // 36 bytes, then one 24 byte loop
#define MIDDLE_C 60
#define NANOSECONDS_PER_SECOND 1000000000
#define AIFF_COMMON_CHUNK_SIZE 18
#define AIFF_EXPONENT_BIAS 16383

#define LEFT 0
#define RIGHT COCO_JOYSTICK_MAXIMUM
#define UP 0
#define DOWN COCO_JOYSTICK_MAXIMUM
#define CENTER COCO_JOYSTICK_CENTER

// drops, the ball and the bird kill the player here. jumping to the no collision path instead
// keeps the scripted player alive. falls still kill
#define KILL_ON_CONTACT_ADDRESS 0xc2dd
#define NO_CONTACT_ADDRESS 0xc2d6
#define OPCODE_JMP_EXTENDED 0x7e

struct PlayStep
{
    int fields;
    dl_u8 joystickX;
    dl_u8 joystickY;
    bool buttonPressed;
    dl_u8 sound; // the sound cut from this step's fields
};

// chamber 0, from the title screen
static const PlayStep playScript[] =
{
    { 60,  CENTER, CENTER, false, NO_SOUND },                // title screen
    { 3,   CENTER, CENTER, true,  NO_SOUND },                // start
    { 258, CENTER, CENTER, false, SOUND_SCREEN_TRANSITION }, // wipe, then regenerate
    { 100, LEFT,   CENTER, false, NO_SOUND },
    { 10,  CENTER, CENTER, false, NO_SOUND },
    { 2,   CENTER, CENTER, true,  SOUND_JUMP },              // jump in place
    { 47,  CENTER, CENTER, false, SOUND_JUMP },
    { 53,  CENTER, CENTER, false, SOUND_LAND },
    { 353, LEFT,   CENTER, false, SOUND_RUN },               // to the bottom left rope
    { 10,  CENTER, CENTER, false, NO_SOUND },
    { 2,   CENTER, CENTER, true,  NO_SOUND },                // jump onto it
    { 40,  CENTER, CENTER, false, NO_SOUND },
    { 100, CENTER, UP,     false, NO_SOUND },
    { 50,  CENTER, DOWN,   false, SOUND_CLIMB_DOWN },
    { 156, CENTER, UP,     false, SOUND_CLIMB_UP },          // to the top
    { 2,   RIGHT,  CENTER, true,  NO_SOUND },                // jump right, into the money bag
    { 48,  RIGHT,  CENTER, false, NO_SOUND },
    { 11,  RIGHT,  CENTER, false, SOUND_PICKUP },
    { 11,  RIGHT,  CENTER, false, NO_SOUND },
    { 120, CENTER, CENTER, false, SOUND_SPLAT },             // lands too far down
};

struct SoundCut
{
    const char* name;
    int loopFields; // 0 if it plays once
};

// in dl_sound.h order
static const SoundCut soundCuts[SOUND_NUM_SOUNDS] =
{
    { "jump",       0 },
    { "land",       0 },
    { "transition", 0 },
    { "splat",      0 },
    { "pickup",     0 },
    { "run",        64 },  // 4 run cycles
    { "climb_up",   128 },
    { "climb_down", 48 },
};

enum FileType
{
    FileType_Wav,
    FileType_Aiff,
    FileType_Raw, // just the samples
};

// what a port asks for on the command line
struct SoundSettings
{
    std::filesystem::path destinationPath = "generated";
    FileType fileType = FileType_Wav;
    int sampleRate = 44100;
    int bitsPerSample = 8; // 8 bit is unsigned in a .wav, signed otherwise
    int channelCount = 1;
    bool writeLoops = false; // .wav only
    double volumes[SOUND_NUM_SOUNDS] = { 1, 1, 1, 1, 1, 1, 1, 1 };
    std::string fileNames[SOUND_NUM_SOUNDS]; // without the extension
};

// the average level over each sample, in 8 bit units
static std::vector<double> renderSamples(const std::vector<CocoMachine::SoundChange>& soundChanges,
                                         uint64_t startCycle,
                                         uint64_t endCycle,
                                         int sampleRate)
{
    std::vector<double> samples;
    double cyclesPerSample = static_cast<double>(COCO_CYCLES_PER_SECOND) / sampleRate;
    size_t sampleCount = static_cast<size_t>((endCycle - startCycle) / cyclesPerSample);

    size_t changeIndex = 0;
    dl_u8 level = 0;

    while (changeIndex < soundChanges.size() && soundChanges[changeIndex].cycle <= startCycle)
    {
        level = soundChanges[changeIndex].level;
        changeIndex++;
    }

    for (size_t loop = 0; loop < sampleCount; loop++)
    {
        double sampleStart = startCycle + loop * cyclesPerSample;
        double sampleEnd = sampleStart + cyclesPerSample;
        double position = sampleStart;
        double levelTotal = 0;

        while (changeIndex < soundChanges.size() && soundChanges[changeIndex].cycle < sampleEnd)
        {
            levelTotal += level * (soundChanges[changeIndex].cycle - position);
            position = static_cast<double>(soundChanges[changeIndex].cycle);
            level = soundChanges[changeIndex].level;
            changeIndex++;
        }

        levelTotal += level * (sampleEnd - position);

        double averageLevel = levelTotal / cyclesPerSample;
        samples.push_back(averageLevel * UNITS_PER_DAC_LEVEL);
    }

    return samples;
}

// a jump pulse lasts until the drops are drawn, so its length depends on what the ball and drops
// are doing, which changes from jump to jump. every pulse gets the most usual length, or one busy
// frame would thunk in every jump
static std::vector<CocoMachine::SoundChange> evenPulseLengths(const std::vector<CocoMachine::SoundChange>& soundChanges,
                                                              uint64_t startCycle,
                                                              uint64_t endCycle)
{
    std::vector<CocoMachine::SoundChange> pulseChanges;

    for (const CocoMachine::SoundChange& change : soundChanges)
    {
        if (change.cycle >= startCycle && change.cycle <= endCycle)
        {
            pulseChanges.push_back(change);
        }
    }

    std::vector<uint64_t> pulseLengths;
    uint64_t pulseStart = 0;
    dl_u8 previousLevel = 0;

    for (const CocoMachine::SoundChange& change : pulseChanges)
    {
        if (previousLevel == 0 && change.level != 0)
        {
            pulseStart = change.cycle;
        }
        else if (previousLevel != 0 && change.level == 0)
        {
            pulseLengths.push_back(change.cycle - pulseStart);
        }

        previousLevel = change.level;
    }

    if (pulseLengths.empty())
    {
        return pulseChanges;
    }

    std::sort(pulseLengths.begin(), pulseLengths.end());
    uint64_t usualLength = pulseLengths[pulseLengths.size() / 2];
    previousLevel = 0;

    for (CocoMachine::SoundChange& change : pulseChanges)
    {
        if (previousLevel == 0 && change.level != 0)
        {
            pulseStart = change.cycle;
        }
        else if (previousLevel != 0 && change.level == 0)
        {
            change.cycle = pulseStart + usualLength;
        }

        previousLevel = change.level;
    }

    return pulseChanges;
}

// every channel gets the same sample. a volume that goes past the top clips
static std::vector<dl_u8> encodeSamples(const std::vector<double>& samples, const SoundSettings& settings, double volume)
{
    std::vector<dl_u8> data;
    bool bigEndian = (settings.fileType == FileType_Aiff);

    for (double sample : samples)
    {
        for (int loop = 0; loop < settings.channelCount; loop++)
        {
            if (settings.bitsPerSample == 8)
            {
                long value = std::clamp(std::lround(sample * volume), SIGNED_8BIT_MINIMUM, SIGNED_8BIT_MAXIMUM);

                if (settings.fileType == FileType_Wav)
                {
                    value += UNSIGNED_8BIT_SILENCE;
                }

                data.push_back(static_cast<dl_u8>(value));
            }
            else
            {
                long clampedValue = std::clamp(std::lround(sample * volume * UNITS_8BIT_TO_16BIT),
                                               SIGNED_16BIT_MINIMUM,
                                               SIGNED_16BIT_MAXIMUM);
                dl_u16 value = static_cast<dl_u16>(clampedValue);
                dl_u8 lowByte = static_cast<dl_u8>(value & 0xff);
                dl_u8 highByte = static_cast<dl_u8>(value >> 8);

                data.push_back(bigEndian ? highByte : lowByte);
                data.push_back(bigEndian ? lowByte : highByte);
            }
        }
    }

    return data;
}

static void writeLittleEndian(std::ofstream& file, dl_u32 value, int byteCount)
{
    for (int loop = 0; loop < byteCount; loop++)
    {
        file.put(static_cast<char>((value >> (loop * 8)) & 0xff));
    }
}

static void writeBigEndian(std::ofstream& file, uint64_t value, int byteCount)
{
    for (int loop = byteCount - 1; loop >= 0; loop--)
    {
        file.put(static_cast<char>((value >> (loop * 8)) & 0xff));
    }
}

// chunks with an odd size get a pad byte
static void writeData(std::ofstream& file, const std::vector<dl_u8>& data)
{
    file.write(reinterpret_cast<const char*>(data.data()), data.size());

    if (data.size() & 1)
    {
        file.put(0);
    }
}

// a sampler chunk with one loop over the whole sound, for players that loop from it
static void writeWavLoop(std::ofstream& file, const SoundSettings& settings, dl_u32 frameCount)
{
    file.write("smpl", 4);
    writeLittleEndian(file, WAV_SAMPLER_CHUNK_SIZE, 4);
    writeLittleEndian(file, 0, 4); // manufacturer
    writeLittleEndian(file, 0, 4); // product
    writeLittleEndian(file, NANOSECONDS_PER_SECOND / settings.sampleRate, 4); // sample period
    writeLittleEndian(file, MIDDLE_C, 4); // plays at its own pitch on this note
    writeLittleEndian(file, 0, 4); // pitch fraction
    writeLittleEndian(file, 0, 4); // smpte format
    writeLittleEndian(file, 0, 4); // smpte offset
    writeLittleEndian(file, 1, 4); // loop count
    writeLittleEndian(file, 0, 4); // sampler data size
    writeLittleEndian(file, 0, 4); // loop id
    writeLittleEndian(file, 0, 4); // forward
    writeLittleEndian(file, 0, 4); // first frame
    writeLittleEndian(file, frameCount - 1, 4); // last frame
    writeLittleEndian(file, 0, 4); // fraction
    writeLittleEndian(file, 0, 4); // play count. 0 is forever
}

static void saveWav(const std::string& path, const SoundSettings& settings, const std::vector<dl_u8>& data, bool looping)
{
    std::ofstream file(path, std::ios::binary);
    dl_u32 dataSize = static_cast<dl_u32>(data.size());
    dl_u32 bytesPerFrame = settings.channelCount * settings.bitsPerSample / 8;
    dl_u32 loopChunkSize = looping ? 8 + WAV_SAMPLER_CHUNK_SIZE : 0;

    file.write("RIFF", 4);
    writeLittleEndian(file, WAV_HEADER_SIZE - 8 + loopChunkSize + dataSize + (dataSize & 1), 4);
    file.write("WAVE", 4);
    file.write("fmt ", 4);
    writeLittleEndian(file, 16, 4); // format chunk size
    writeLittleEndian(file, 1, 2);  // pcm
    writeLittleEndian(file, settings.channelCount, 2);
    writeLittleEndian(file, settings.sampleRate, 4);
    writeLittleEndian(file, settings.sampleRate * bytesPerFrame, 4); // bytes per second
    writeLittleEndian(file, bytesPerFrame, 2);
    writeLittleEndian(file, settings.bitsPerSample, 2);

    if (looping)
    {
        writeWavLoop(file, settings, dataSize / bytesPerFrame);
    }

    file.write("data", 4);
    writeLittleEndian(file, dataSize, 4);
    writeData(file, data);
}

// the sample rate is an 80 bit float: exponent, then a mantissa with its top bit set
static void writeAiffSampleRate(std::ofstream& file, int sampleRate)
{
    int highestBit = 0;

    while ((sampleRate >> (highestBit + 1)) != 0)
    {
        highestBit++;
    }

    writeBigEndian(file, AIFF_EXPONENT_BIAS + highestBit, 2);
    writeBigEndian(file, static_cast<uint64_t>(sampleRate) << (63 - highestBit), 8);
}

static void saveAiff(const std::string& path, const SoundSettings& settings, const std::vector<dl_u8>& data)
{
    std::ofstream file(path, std::ios::binary);
    dl_u32 dataSize = static_cast<dl_u32>(data.size());
    dl_u32 frameCount = dataSize / (settings.channelCount * settings.bitsPerSample / 8);
    dl_u32 soundDataChunkSize = 8 + dataSize; // offset and block size, then the samples

    file.write("FORM", 4);
    writeBigEndian(file, 4 + 8 + AIFF_COMMON_CHUNK_SIZE + 8 + soundDataChunkSize + (dataSize & 1), 4);
    file.write("AIFF", 4);
    file.write("COMM", 4);
    writeBigEndian(file, AIFF_COMMON_CHUNK_SIZE, 4);
    writeBigEndian(file, settings.channelCount, 2);
    writeBigEndian(file, frameCount, 4);
    writeBigEndian(file, settings.bitsPerSample, 2);
    writeAiffSampleRate(file, settings.sampleRate);
    file.write("SSND", 4);
    writeBigEndian(file, soundDataChunkSize, 4);
    writeBigEndian(file, 0, 4); // offset
    writeBigEndian(file, 0, 4); // block size
    writeData(file, data);
}

static void saveRaw(const std::string& path, const std::vector<dl_u8>& data)
{
    std::ofstream file(path, std::ios::binary);
    file.write(reinterpret_cast<const char*>(data.data()), data.size());
}

static void saveSound(int soundIndex, const SoundSettings& settings, const std::vector<double>& samples)
{
    std::vector<dl_u8> data = encodeSamples(samples, settings, settings.volumes[soundIndex]);
    std::string path = (settings.destinationPath / settings.fileNames[soundIndex]).string();

    switch (settings.fileType)
    {
        case FileType_Wav:
        {
            saveWav(path + ".wav", settings, data, settings.writeLoops && soundCuts[soundIndex].loopFields != 0);
            break;
        }
        case FileType_Aiff:
        {
            saveAiff(path + ".aiff", settings, data);
            break;
        }
        case FileType_Raw:
        {
            saveRaw(path + ".raw", data);
            break;
        }
    }
}

static void saveSounds(const std::vector<dl_u8>& downlandRom, const SoundSettings& settings)
{
    CocoMachine machine(downlandRom);

    machine.patchRom(KILL_ON_CONTACT_ADDRESS,
                     { OPCODE_JMP_EXTENDED, NO_CONTACT_ADDRESS >> 8, NO_CONTACT_ADDRESS & 0xff });

    // the cycles each sound's steps cover
    std::array<uint64_t, SOUND_NUM_SOUNDS> windowStarts;
    std::array<uint64_t, SOUND_NUM_SOUNDS> windowEnds;
    windowStarts.fill(UINT64_MAX);
    windowEnds.fill(0);

    for (const PlayStep& step : playScript)
    {
        uint64_t stepStart = machine.cycle();

        machine.joystickX = step.joystickX;
        machine.joystickY = step.joystickY;
        machine.buttonPressed = step.buttonPressed;

        for (int loop = 0; loop < step.fields; loop++)
        {
            machine.runField();
        }

        if (step.sound != NO_SOUND)
        {
            windowStarts[step.sound] = std::min(windowStarts[step.sound], stepStart);
            windowEnds[step.sound] = std::max(windowEnds[step.sound], machine.cycle());
        }
    }

    std::filesystem::create_directories(settings.destinationPath);

    for (int loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
    {
        // from the first time the level goes up to the last time it's back to 0
        uint64_t soundStart = 0;
        uint64_t soundEnd = 0;

        for (const CocoMachine::SoundChange& change : machine.soundChanges)
        {
            if (change.cycle < windowStarts[loop] || change.cycle >= windowEnds[loop])
            {
                continue;
            }

            if (soundStart == 0 && change.level != 0)
            {
                soundStart = change.cycle;
            }

            if (soundStart != 0 && change.level == 0)
            {
                soundEnd = change.cycle;
            }
        }

        const SoundCut& soundCut = soundCuts[loop];

        if (soundEnd == 0)
        {
            throw std::runtime_error(std::string("the script made no ") + soundCut.name + " sound");
        }

        if (soundCut.loopFields != 0)
        {
            soundEnd = soundStart + static_cast<uint64_t>(soundCut.loopFields) * COCO_CYCLES_PER_FIELD;
        }

        if (loop == SOUND_JUMP)
        {
            std::vector<CocoMachine::SoundChange> jumpChanges = evenPulseLengths(machine.soundChanges, soundStart, soundEnd);
            soundEnd = jumpChanges.back().cycle;
            saveSound(loop, settings, renderSamples(jumpChanges, soundStart, soundEnd, settings.sampleRate));
        }
        else
        {
            saveSound(loop, settings, renderSamples(machine.soundChanges, soundStart, soundEnd, settings.sampleRate));
        }
    }
}

static std::vector<dl_u8> loadFile(const std::string& path)
{
    std::ifstream file(path, std::ios::binary);

    if (!file)
    {
        throw std::runtime_error("can't open " + path);
    }

    return std::vector<dl_u8>(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
}

static double parseNumber(const std::string& text, const std::string& option)
{
    size_t parsedLength = 0;
    double number = 0;

    try
    {
        number = std::stod(text, &parsedLength);
    }
    catch (const std::exception&)
    {
        parsedLength = 0;
    }

    if (parsedLength == 0 || parsedLength != text.size())
    {
        throw std::runtime_error(option + " needs a number, not " + text);
    }

    return number;
}

// -1 for all of them
static int findSound(const std::string& name)
{
    if (name == "all")
    {
        return -1;
    }

    for (int loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
    {
        if (name == soundCuts[loop].name)
        {
            return loop;
        }
    }

    throw std::runtime_error("there's no sound called " + name);
}

static void printHelp()
{
    std::cout << "DLSoundGenerator: run it in a port's folder. It plays the rom and writes the sound effects.\n";
    std::cout << "usage: DLSoundGenerator -rom <downland.rom> [options]\n";
    std::cout << "  -rom <path>              the Downland V1.1 rom. build_and_run.bat passes the one in the root folder\n";
    std::cout << "  -out <folder>            where the sounds go. generated by default. it isn't cleared first,\n";
    std::cout << "                           so run it after DLExporter, which clears generated\n";
    std::cout << "  -wav | -aiff | -raw      the file type. raw is just the samples. wav by default\n";
    std::cout << "  -rate <hz>               44100 by default\n";
    std::cout << "  -bits <8|16>             8 by default. 8 bit is unsigned in a .wav, signed otherwise\n";
    std::cout << "  -stereo                  the same sound in both channels. mono by default\n";
    std::cout << "  -loop                    the looping sounds' .wav files loop over the whole sound (a smpl chunk)\n";
    std::cout << "  -volume <sound> <gain>   1 is as loud as the old recordings. past the top clips\n";
    std::cout << "  -name <sound> <name>     the file name, without the extension. the sound's name by default\n";
    std::cout << "sounds: all (for -volume)";

    for (const SoundCut& soundCut : soundCuts)
    {
        std::cout << ", " << soundCut.name;
    }

    std::cout << "\n";
}

static int generateSounds(int argumentCount, char* arguments[])
{
    std::string romPath;
    SoundSettings settings;

    for (int loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
    {
        settings.fileNames[loop] = soundCuts[loop].name;
    }

    for (int loop = 1; loop < argumentCount; loop++)
    {
        std::string argument = arguments[loop];
        int valuesLeft = argumentCount - loop - 1;

        if (argument == "-rom" && valuesLeft >= 1)
        {
            romPath = arguments[++loop];
        }
        else if (argument == "-out" && valuesLeft >= 1)
        {
            settings.destinationPath = arguments[++loop];
        }
        else if (argument == "-wav")
        {
            settings.fileType = FileType_Wav;
        }
        else if (argument == "-aiff")
        {
            settings.fileType = FileType_Aiff;
        }
        else if (argument == "-raw")
        {
            settings.fileType = FileType_Raw;
        }
        else if (argument == "-rate" && valuesLeft >= 1)
        {
            settings.sampleRate = static_cast<int>(parseNumber(arguments[++loop], argument));
        }
        else if (argument == "-bits" && valuesLeft >= 1)
        {
            settings.bitsPerSample = static_cast<int>(parseNumber(arguments[++loop], argument));
        }
        else if (argument == "-stereo")
        {
            settings.channelCount = 2;
        }
        else if (argument == "-loop")
        {
            settings.writeLoops = true;
        }
        else if (argument == "-volume" && valuesLeft >= 2)
        {
            int soundIndex = findSound(arguments[++loop]);
            double gain = parseNumber(arguments[++loop], argument);

            for (int soundLoop = 0; soundLoop < SOUND_NUM_SOUNDS; soundLoop++)
            {
                if (soundIndex == -1 || soundIndex == soundLoop)
                {
                    settings.volumes[soundLoop] *= gain;
                }
            }
        }
        else if (argument == "-name" && valuesLeft >= 2)
        {
            int soundIndex = findSound(arguments[++loop]);

            if (soundIndex == -1)
            {
                throw std::runtime_error("-name needs one sound, not all");
            }

            settings.fileNames[soundIndex] = arguments[++loop];
        }
        else
        {
            printHelp();
            return 1;
        }
    }

    if (romPath.empty())
    {
        printHelp();
        return 1;
    }

    if (settings.bitsPerSample != 8 && settings.bitsPerSample != 16)
    {
        throw std::runtime_error("-bits is 8 or 16");
    }

    if (settings.sampleRate < MINIMUM_SAMPLE_RATE || settings.sampleRate > MAXIMUM_SAMPLE_RATE)
    {
        throw std::runtime_error("-rate is " + std::to_string(MINIMUM_SAMPLE_RATE) + " to " + std::to_string(MAXIMUM_SAMPLE_RATE));
    }

    if (!std::filesystem::exists(romPath))
    {
        std::cerr << "DLSoundGenerator: no rom at " << std::filesystem::absolute(romPath).lexically_normal().string() << "\n";
        return 1;
    }

    saveSounds(loadFile(romPath), settings);

    std::cout << "**** DLSoundGenerator END\n";
    return 0;
}

// print what went wrong instead of crashing without a word
int main(int argumentCount, char* arguments[])
{
    try
    {
        return generateSounds(argumentCount, arguments);
    }
    catch (const std::exception& exception)
    {
        std::cerr << "DLSoundGenerator: " << exception.what() << "\n";
        return 1;
    }
}
