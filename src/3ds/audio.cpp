#include "audio.h"
//#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#include "minimp3_ex.h"
#include "globals.hpp"
#include <vector>
#include "soundloader.h"
#include "time_util.hpp"
#include "fs.hpp"
#include "utils.hpp"
#include <iostream>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>


// The audio engine had some problems where i literally couldn't figure out some sound playback stuff.
// This is the result of some aggressive rewriting using chatbots. 


// One music buffer = sampleRate / MUSIC_BUFFER_DIVISOR frames
#define MUSIC_BUFFER_DIVISOR 20

// ---------------- Sounds (channels 2-22) ----------------

void SetSoundVolume(Sound *sound, float volume){
    sound->volume = std::max(0.0f, std::min(volume, 1.0f));
}

void SetSoundPan(Sound *sound, float pan){
    sound->pan = std::max(0.0f, std::min(pan, 1.0f));
}

static void releaseChannel(int i){
    ndspChnWaveBufClear(i);
    Global.channelOccupied[i] = false;
    Global.soundAtChannel[i] = NULL;
}

// compares the sample data, so copies of a Sound match too
static void stopSoundChannels(const Sound *sound){
    for(int i = 2; i < 23; i++){
        Sound *other = Global.soundAtChannel[i];
        if(other && other->waveBuf.data_vaddr == sound->waveBuf.data_vaddr) releaseChannel(i);
    }
}

void PlaySound(Sound *sound){
    if(!sound->loaded) return;

    // one waveBuf can only be queued once, so restart it if it's already playing
    stopSoundChannels(sound);

    for(int i = 2; i < 23; i++){
        Sound *other = Global.soundAtChannel[i];
        if(Global.channelOccupied[i] && (!other || other->waveBuf.status == NDSP_WBUF_DONE))
            releaseChannel(i);
    }

    for(int i = 2; i < 23; i++){
        if(Global.channelOccupied[i]) continue;

        float mix[12];
        memset(mix, 0, sizeof(mix));
        mix[0] = sound->volume * std::max(0.0f, std::min(sound->pan * 2.0f, 1.0f));
        mix[1] = sound->volume * std::max(0.0f, std::min((1.0f - sound->pan) * 2.0f, 1.0f));
        ndspChnWaveBufClear(i);
        ndspChnSetMix(i, mix);
        ndspSetMasterVol(1.0f);
        ndspChnSetInterp(i, NDSP_INTERP_LINEAR);
        ndspChnSetRate(i, sound->sampleRate);
        ndspChnSetFormat(i, NDSP_FORMAT_MONO_PCM16);

        sound->waveBuf.status = NDSP_WBUF_FREE;
        ndspChnWaveBufAdd(i, &sound->waveBuf);

        sound->id = i;
        Global.channelOccupied[i] = true;
        Global.soundAtChannel[i] = sound;
        return;
    }
    std::cout << "\e[1;36m[3DS] \e[38;5;220m" << "No free channels left...\n";
}

void UnloadSound(Sound *sound){
    if(!sound->loaded) return;

    stopSoundChannels(sound); // other sounds keep playing
    linearFree((void *)sound->waveBuf.data_vaddr);
    Global.totalNumOfSamples -= sound->sampleSize;
    sound->id = 0;
    sound->loaded = false;
    sound->waveBuf.nsamples = 0;
    sound->channels = 0;
    sound->sampleRate = 0;
    sound->sampleSize = 0;
}

Sound LoadSound(const char *fileName){
    return decodeSoundFromFile(fileName);
}

bool IsSoundReady(Sound *sound){
    return sound->loaded;
}

void InitAudioDevice(){
    ndspInit();
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspSetClippingMode(NDSP_CLIP_SOFT);
    ndspSetMasterVol(1.0f);
    Global.soundAtChannel.assign(24, NULL);
    for(int i = 0; i < 24; i++) Global.channelOccupied[i] = false;
}

void SetAudioStreamBufferSizeDefault(int size){}

// ---------------- Music streaming (channel 0) ----------------

static const int NUM_MUSIC_BUFFERS = 2;               // must fit in Music::waveBuf
static const size_t MAX_IN_MEMORY = 8 * 1024 * 1024;  // bigger files are streamed

// dec must stay the first member: music->decoder points at it
struct Mp3Source {
    mp3dec_ex_t dec;
    mp3dec_io_t io;   // the decoder keeps a pointer to this
    FILE *file;       // NULL when decoding from memory
};

static size_t mp3Read(void *buf, size_t size, void *user){
    return fread(buf, 1, size, (FILE *)user);
}

static int mp3Seek(uint64_t position, void *user){
    return fseek((FILE *)user, (long)position, SEEK_SET);
}

static int musicBufferFrames(const Music *music){
    return music->sampleRate / MUSIC_BUFFER_DIVISOR;
}

// Call only once the music thread has stopped
void FreeMusicData(Music *music){
    if(music->decoder){
        Mp3Source *src = (Mp3Source *)music->decoder;
        mp3dec_ex_close(&src->dec);
        if(src->file) fclose(src->file);
        free(src);
        music->decoder = NULL;
    }
    if(music->oggdecoder){
        stb_vorbis_close(music->oggdecoder);
        music->oggdecoder = NULL;
    }
    free(music->fileBuffer); // normal heap now, not linear
    music->fileBuffer = NULL;
    for(int i = 0; i < NUM_MUSIC_BUFFERS; i++){
        if(music->waveBuf[i].data_vaddr) linearFree((void *)music->waveBuf[i].data_vaddr);
        music->waveBuf[i].data_vaddr = NULL;
    }
    music->loaded = false;
    Global.MusicLoaded = false;
}

// Decodes the next chunk. Returns false at end of file.
static bool fillBuffer(Music *music, int i){
    ndspWaveBuf *buf = &music->waveBuf[i];
    s16 *out = (s16 *)buf->data_vaddr;
    int ch = music->channels;
    int frames = musicBufferFrames(music);

    buf->nsamples = music->oggplayback
        ? stb_vorbis_get_samples_short_interleaved(music->oggdecoder, ch, out, frames * ch)
        : mp3dec_ex_read(music->decoder, out, frames * ch) / ch;
    buf->status = NDSP_WBUF_FREE;
    if(buf->nsamples == 0) return false;

    DSP_FlushDataCache(out, buf->nsamples * ch * sizeof(s16));
    return true;
}

static void setupChannel(const Music *music, int channel){
    ndspChnReset(channel);
    ndspChnWaveBufClear(channel);
    ndspChnSetInterp(channel, NDSP_INTERP_LINEAR);
    ndspChnSetRate(channel, music->sampleRate);
    ndspChnSetFormat(channel, music->channels == 1 ? NDSP_FORMAT_MONO_PCM16
                                                   : NDSP_FORMAT_STEREO_PCM16);
    float mix[12];
    memset(mix, 0, sizeof(mix));
    mix[0] = mix[1] = music->volume;
    ndspChnSetMix(channel, mix);
    ndspSetMasterVol(1.0f);
}

void MusicThread(Music *music){
    const int channel = 0;
    int next = 0; // the buffer that will finish first

    music->offset = 0;
    music->playedChannels = 0;
    music->lastTimePlayed = 0;

    std::cout << "\e[1;36m[3DS] \e[38;5;40m" << "started music thread" << std::endl;

    // the buffers were already filled by the loader
    setupChannel(music, channel);
    for(int i = 0; i < NUM_MUSIC_BUFFERS; i++){
        music->waveBuf[i].status = NDSP_WBUF_FREE;
        if(music->waveBuf[i].nsamples > 0) ndspChnWaveBufAdd(channel, &music->waveBuf[i]);
    }
    bool eof = false;

    while(true){
        MutexLock(MUSIC_BLOCK, MUSICTHREAD_ID);
        u32 command = music->command & 0x000000FF;
        u64 seekMs = music->seek;
        MutexUnlock(MUSIC_BLOCK, MUSICTHREAD_ID);

        if((command & 0x0F) == 0x0F) break; // stop: no draining, so pause can't hang it

        if((command & 0xF0) == 0xF0){
            bool wasPaused = ndspChnIsPaused(channel);
            setupChannel(music, channel); // releases the old buffers
            ndspChnSetPaused(channel, true);

            u64 frame = seekMs * music->sampleRate / 1000;
            if(music->oggplayback) stb_vorbis_seek(music->oggdecoder, frame);
            else mp3dec_ex_seek(music->decoder, frame * music->channels);

            eof = false;
            next = 0;
            for(int i = 0; i < NUM_MUSIC_BUFFERS && !eof; i++){
                if(fillBuffer(music, i)) ndspChnWaveBufAdd(channel, &music->waveBuf[i]);
                else eof = true;
            }

            MutexLock(MUSIC_BLOCK, MUSICTHREAD_ID);
            music->offset = seekMs;
            music->playedChannels = 0;
            music->lastTimePlayed = seekMs;
            if(music->seek == seekMs){ // otherwise a newer seek is waiting
                u32 cleared = music->command & 0xFFFFFF0F;
                AtomicSwap(&(music->command), cleared);
            }
            MutexUnlock(MUSIC_BLOCK, MUSICTHREAD_ID);
            ndspChnSetPaused(channel, wasPaused);
        }

        SleepInMs(10);

        // refill in playback order, even after an underrun
        while(!eof && music->waveBuf[next].status == NDSP_WBUF_DONE){
            if(fillBuffer(music, next)){
                music->playedChannels++;
                ndspChnWaveBufAdd(channel, &music->waveBuf[next]);
                next = (next + 1) % NUM_MUSIC_BUFFERS;
            }else{
                eof = true;
            }
        }

        if(eof){
            bool busy = false;
            for(int i = 0; i < NUM_MUSIC_BUFFERS; i++){
                u8 status = music->waveBuf[i].status;
                if(status == NDSP_WBUF_QUEUED || status == NDSP_WBUF_PLAYING) busy = true;
            }
            if(!busy) break; // everything has been heard
        }
    }

    ndspChnReset(channel);
    ndspChnWaveBufClear(channel);
    MutexLock(MUSIC_BLOCK, MUSICTHREAD_ID);
    music->playing = false;
    music->ended = true;
    MutexUnlock(MUSIC_BLOCK, MUSICTHREAD_ID);
}

// Sets up buffers once a decoder is open
static bool finishLoad(Music *music){
    size_t bytes = musicBufferFrames(music) * music->channels * sizeof(s16);
    for(int i = 0; i < NUM_MUSIC_BUFFERS; i++){
        music->waveBuf[i].data_vaddr = linearAlloc(bytes);
        if(!music->waveBuf[i].data_vaddr) return false;
    }
    for(int i = 0; i < NUM_MUSIC_BUFFERS; i++){
        if(!fillBuffer(music, i)) break;
    }
    music->volume = 1.0f;
    music->playing = false;
    music->paused = true;
    music->loaded = true;
    music->frameCount = 1; // debug
    Global.MusicLoaded = true;
    return true;
}

// Uses music->fileBuffer if set, otherwise streams from filename
static bool openDecoder(Music *music, const char *filename, bool isOgg){
    music->oggplayback = isOgg;
    if(isOgg){
        int error = 0;
        music->oggdecoder = music->fileBuffer
            ? stb_vorbis_open_memory(music->fileBuffer, music->fileSize, &error, NULL)
            : stb_vorbis_open_filename(filename, &error, NULL);
        if(!music->oggdecoder) return false;

        stb_vorbis_info info = stb_vorbis_get_info(music->oggdecoder);
        music->sampleRate = info.sample_rate;
        music->channels = info.channels > 2 ? 2 : info.channels;
        music->length = (u64)(stb_vorbis_stream_length_in_seconds(music->oggdecoder) * 1000.0f);
    }else{
        Mp3Source *src = (Mp3Source *)calloc(1, sizeof(Mp3Source));
        if(!src) return false;
        music->decoder = &src->dec; // FreeMusicData cleans up from here

        int result = -1;
        if(music->fileBuffer){
            result = mp3dec_ex_open_buf(&src->dec, music->fileBuffer, music->fileSize, MP3D_SEEK_TO_SAMPLE);
        }else if((src->file = fopen(filename, "rb")) != NULL){
            src->io.read = mp3Read;
            src->io.read_data = src->file;
            src->io.seek = mp3Seek;
            src->io.seek_data = src->file;
            result = mp3dec_ex_open_cb(&src->dec, &src->io, MP3D_SEEK_TO_SAMPLE);
        }
        if(result != 0 || src->dec.info.hz <= 0 || src->dec.info.channels <= 0) return false;

        music->sampleRate = src->dec.info.hz;
        music->channels = src->dec.info.channels;
        music->length = src->dec.samples * 1000 / src->dec.info.hz / src->dec.info.channels;
    }
    return true;
}

Music LoadMusicStreamFromMemory(const char *fileType, const unsigned char *data, int dataSize){
    Music music = {0};
    if(Global.MusicLoaded || !data || dataSize < 4) return music;
    (void)fileType; // the format is detected from the data

    // keep our own copy, so the caller can free theirs
    music.fileBuffer = (uint8_t *)malloc(dataSize);
    if(!music.fileBuffer) return music;
    memcpy(music.fileBuffer, data, dataSize);
    music.fileSize = dataSize;
    music.memory = true;

    bool isOgg = memcmp(data, "OggS", 4) == 0;
    if(!openDecoder(&music, NULL, isOgg) || !finishLoad(&music)){
        std::cout << "\e[1;36m[3DS] \e[38;5;88m" << "Failed to load music from memory" << std::endl;
        FreeMusicData(&music);
    }
    return music;
}

Music LoadMusicStream(const char *filename){
    Music music = {0};
    if(Global.MusicLoaded) return music;

    FILE *file = fopen(filename, "rb");
    if(!file){
        std::cout << "\e[1;36m[3DS] \e[38;5;88m" << "Failed to open: " << get_filename(filename) << std::endl;
        return music;
    }

    char tag[4];
    if(fread(tag, 1, 4, file) != 4){
        std::cout << "\e[1;36m[3DS] \e[38;5;88m" << "Failed to read: " << get_filename(filename) << std::endl;
        fclose(file);
        return music;
    }
    bool isOgg = memcmp(tag, "OggS", 4) == 0;

    fseek(file, 0, SEEK_END);
    long size = ftell(file);
    fseek(file, 0, SEEK_SET);
    music.fileSize = size > 0 ? size : 0;

    // small files go into RAM; if that fails we just stream
    if(size > 0 && (size_t)size <= MAX_IN_MEMORY){
        music.fileBuffer = (uint8_t *)malloc(size);
        if(music.fileBuffer && fread(music.fileBuffer, 1, size, file) != (size_t)size){
            free(music.fileBuffer);
            music.fileBuffer = NULL;
        }
    }
    fclose(file);
    music.memory = music.fileBuffer != NULL;

    if(!openDecoder(&music, filename, isOgg) || !finishLoad(&music)){
        std::cout << "\e[1;36m[3DS] \e[38;5;88m" << "Failed to load music: " << get_filename(filename) << std::endl;
        FreeMusicData(&music);
        return music;
    }
    std::cout << "\e[1;36m[3DS] \e[38;5;40m" << "Loaded music: " << get_filename(filename) << std::endl;
    return music;
}

// ---------------- Music controls ----------------

static void joinMusicThread(Music *music){
    if(!music->thread) return;
    threadJoin(music->thread, U64_MAX);
    threadFree(music->thread);
    music->thread = NULL;
}

void PlayMusicStream(Music *music){
    MutexLock(MUSIC_BLOCK, UPDATETHREAD_ID);
    if(Global.MusicLoaded && music->loaded && !music->playing){
        joinMusicThread(music); // left over if the last song ran to the end

        if(music->ended){ // start again from the beginning
            if(music->oggplayback) stb_vorbis_seek_start(music->oggdecoder);
            else mp3dec_ex_seek(music->decoder, 0);
            for(int i = 0; i < NUM_MUSIC_BUFFERS; i++) fillBuffer(music, i);
        }

        music->playing = true;
        music->ended = false;
        music->paused = false;
        AtomicSwap(&(music->command), 0);
        music->thread = threadCreate((void (*)(void*))MusicThread, music, 32*1024, 0x2F, -1, false);
        if(!music->thread){
            music->playing = false;
            std::cout << "\e[1;36m[3DS] \e[38;5;88m" << "Could not start music thread\n";
        }
    }
    MutexUnlock(MUSIC_BLOCK, UPDATETHREAD_ID);
}

void StopMusicStream(Music *music){
    MutexLock(MUSIC_BLOCK, UPDATETHREAD_ID);
    if(!Global.MusicLoaded || !music->loaded || !music->playing){
        MutexUnlock(MUSIC_BLOCK, UPDATETHREAD_ID);
        return;
    }
    AtomicSwap(&(music->command), 0x0000000F);
    MutexUnlock(MUSIC_BLOCK, UPDATETHREAD_ID); // the thread needs the lock to exit

    joinMusicThread(music);
    music->paused = true;
    music->playing = false;
    music->ended = true;
}

void UnloadMusicStream(Music *music){
    if(!Global.MusicLoaded || !music->loaded) return;
    StopMusicStream(music);
    joinMusicThread(music);
    music->playing = false;
    FreeMusicData(music);
    music->frameCount = 0;
}

void SetMusicVolume(Music *music, float volume){
    MutexLock(MUSIC_BLOCK, UPDATETHREAD_ID);
    music->volume = std::max(0.0f, std::min(volume, 1.0f));
    float mix[12];
    memset(mix, 0, sizeof(mix));
    mix[0] = mix[1] = music->volume;
    ndspChnSetMix(0, mix);
    MutexUnlock(MUSIC_BLOCK, UPDATETHREAD_ID);
}

// Returns right away; the music thread does the seek
void SeekMusicStream(Music *music, float time){
    MutexLock(MUSIC_BLOCK, UPDATETHREAD_ID);
    if(Global.MusicLoaded && music->loaded && music->playing){
        u64 ms = (u64)(std::max(0.0f, time) * 1000.0f);
        music->seek = std::min(ms, (u64)music->length);
        u32 newCommand = music->command | 0x000000F0;
        AtomicSwap(&(music->command), newCommand);
    }
    MutexUnlock(MUSIC_BLOCK, UPDATETHREAD_ID);
}

float GetMusicTimePlayed(Music *music){
    if(!music->loaded) return 0.0f;

    MutexLock(MUSIC_BLOCK, UPDATETHREAD_ID);
    u64 timePlayed;
    if((music->command & 0x000000F0) == 0x000000F0){
        timePlayed = music->seek; // seek still pending
    }else{
        u64 frames = (u64)music->playedChannels * musicBufferFrames(music) + ndspChnGetSamplePos(0);
        timePlayed = music->offset + frames * 1000 / music->sampleRate;
        timePlayed = std::max((u64)music->lastTimePlayed, timePlayed);
        music->lastTimePlayed = timePlayed;
    }
    MutexUnlock(MUSIC_BLOCK, UPDATETHREAD_ID);
    return (float)timePlayed / 1000.0f;
}

float GetMusicTimeLength(Music *music){
    return (float)music->length / 1000.0f;
}

bool IsMusicStreamPlaying(Music *music){
    return music->playing;
}

void UpdateMusicStream(Music *music){}