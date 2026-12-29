#pragma once
#include "soundloader.h"
#define MINIMP3_IMPLEMENTATION
#include "minimp3.h"
#include "minimp3_ex.h"
#include "time_util.hpp"

#define DR_WAV_IMPLEMENTATION
#include "dr_wav.h"

#include "stb_vorbis.h"

#include "globals.hpp"
#include "fs.hpp"

#define MAKEDWORD(a,b,c,d) (((d) << 24) | ((c) << 16) | ((b) << 8) | (a))


// Replaces the old loadmp3, loadogg and loadwav.
// All three output mono PCM16, halving the sample rate if it's above 22050 Hz.

static const size_t CHUNK_FRAMES = 2048; // must be even

static void logFail(const char *what, const char *fileName){
    std::cout << "\e[1;36m[3DS] \e[38;5;88m" << what << ": " << get_filename(fileName) << std::endl;
}

// Returns a malloc'd copy of the whole file, or NULL
static uint8_t *readFile(const char *fileName, size_t *size){
    FILE *file = fopen(fileName, "rb");
    if(!file){
        logFail("Failed to open", fileName);
        return NULL;
    }
    fseek(file, 0, SEEK_END);
    long len = ftell(file);
    fseek(file, 0, SEEK_SET);

    uint8_t *data = (len > 0) ? (uint8_t *)malloc(len) : NULL;
    if(data && fread(data, 1, len, file) != (size_t)len){
        free(data);
        data = NULL;
    }
    fclose(file);

    if(!data) logFail("Failed to read", fileName);
    else *size = (size_t)len;
    return data;
}

static void downmix(const int16_t *in, int16_t *out, size_t count, int channels, int rateDiv){
    int n = channels * rateDiv;
    if(n == 1){
        memcpy(out, in, count * sizeof(int16_t));
    }else if(n == 2){
        for(size_t i = 0; i < count; i++, in += 2) out[i] = (in[0] + in[1]) >> 1;
    }else if(n == 4){
        for(size_t i = 0; i < count; i++, in += 4) out[i] = (in[0] + in[1] + in[2] + in[3]) >> 2;
    }else{
        for(size_t i = 0; i < count; i++, in += n){
            int sum = 0;
            for(int j = 0; j < n; j++) sum += in[j];
            out[i] = sum / n;
        }
    }
}

// decode(buffer, frames) writes interleaved samples and returns the number of frames read
template <typename Decode>
static int fillSound(Sound *sound, size_t totalFrames, int channels, int sampleRate, Decode decode){
    if(channels <= 0 || sampleRate <= 0) return 0;

    int rateDiv = (sampleRate > 22050) ? 2 : 1;
    size_t capacity = totalFrames / rateDiv;
    if(capacity == 0) return 0;

    int16_t *chunk = (int16_t *)malloc(CHUNK_FRAMES * channels * sizeof(int16_t));
    int16_t *audio = (int16_t *)linearAlloc(capacity * sizeof(int16_t));
    size_t written = 0;

    while(chunk && audio && written < capacity){
        size_t got = decode(chunk, CHUNK_FRAMES);
        size_t count = std::min(got / rateDiv, capacity - written);
        downmix(chunk, audio + written, count, channels, rateDiv);
        written += count;
        if(got < CHUNK_FRAMES) break;
    }
    free(chunk);

    if(written == 0){
        if(audio) linearFree(audio);
        return 0;
    }

    memset(&sound->waveBuf, 0, sizeof(sound->waveBuf));
    sound->waveBuf.data_vaddr = audio; // linearFree this when you unload the sound
    sound->waveBuf.nsamples = written;
    DSP_FlushDataCache(audio, written * sizeof(int16_t));
    sound->sampleSize = written;
    sound->sampleRate = sampleRate / rateDiv;
    sound->channels = 1;
    sound->loaded = true;
    Global.totalNumOfSamples += written;
    return 1;
}

int loadmp3(const char *fileName, Sound *sound){
    size_t size = 0;
    uint8_t *data = readFile(fileName, &size);
    if(!data) return 0;

    int ok = 0;
    mp3dec_ex_t *dec = (mp3dec_ex_t *)calloc(1, sizeof(mp3dec_ex_t));
    if(dec && mp3dec_ex_open_buf(dec, data, size, MP3D_SEEK_TO_SAMPLE) == 0 && dec->info.channels > 0){
        int ch = dec->info.channels;
        ok = fillSound(sound, dec->samples / ch, ch, dec->info.hz,
            [&](int16_t *buf, size_t frames){
                return mp3dec_ex_read(dec, buf, frames * ch) / ch;
            });
    }
    if(!ok) logFail("Could not decode mp3", fileName);

    if(dec) mp3dec_ex_close(dec);
    free(dec);
    free(data);
    return ok;
}

int loadogg(const char *fileName, Sound *sound){
    size_t size = 0;
    uint8_t *data = readFile(fileName, &size);
    if(!data) return 0;

    int ok = 0;
    int error = 0;
    stb_vorbis *vorbis = stb_vorbis_open_memory(data, size, &error, NULL);
    if(vorbis){
        stb_vorbis_info info = stb_vorbis_get_info(vorbis);
        int ch = info.channels;
        ok = fillSound(sound, stb_vorbis_stream_length_in_samples(vorbis), ch, info.sample_rate,
            [&](int16_t *buf, size_t frames){
                return (size_t)stb_vorbis_get_samples_short_interleaved(vorbis, ch, buf, frames * ch);
            });
        stb_vorbis_close(vorbis);
    }
    if(!ok) logFail("Could not decode ogg", fileName);

    free(data);
    return ok;
}

int loadwav(const char *fileName, Sound *sound){
    size_t size = 0;
    uint8_t *data = readFile(fileName, &size);
    if(!data) return 0;

    int ok = 0;
    drwav wav;
    if(drwav_init_memory(&wav, data, size, NULL)){
        if(wav.totalPCMFrameCount >= 100){
            ok = fillSound(sound, wav.totalPCMFrameCount, wav.channels, wav.sampleRate,
                [&](int16_t *buf, size_t frames){
                    return (size_t)drwav_read_pcm_frames_s16(&wav, frames, buf);
                });
        }
        drwav_uninit(&wav);
    }
    if(!ok) logFail("Could not load wav", fileName);

    free(data);
    return ok;
}

Sound decodeSoundFromFile(const char *fileName){
    Sound sound = { 0 };
    sound.loaded = false;
    //std::cout << "Loading " << fileName << std::endl;
    FILE* file;
    file = fopen(fileName,"r");
    
    if(file == NULL){
        std::cout << "\e[1;36m[3DS] \e[38;5;88m" << "Failed to open: " << get_filename(fileName) << std::endl;
        fclose(file);
        return sound;
    }
    setvbuf ( file , NULL , _IOFBF , 32768 );
    //std::cout << "loaded file for reading\n";
    fseek(file, 0, SEEK_END);
    int lSize = ftell(file);
    //std::cout << lSize << "bytes are available\n";
    fseek(file, 0, SEEK_SET);

    u32 tag;
    //std::cout << "reading tag\n";
    if(fread(&tag, 1, 4, file) != 4){
        std::cout << "\e[1;36m[3DS] \e[38;5;88m" << "Failed to read: " << get_filename(fileName) << std::endl;
        fclose(file);
        return sound;
    }
    //std::cout << "read tag\n";
    fclose(file);
    //std::cout << "closed file\n";

    if(tag == (u32)MAKEDWORD('O','g','g','S')){
        std::cout << "\e[1;36m[3DS] \e[38;5;236m" << "ogg file: " << get_filename(fileName) << std::endl;
        loadogg(fileName, &sound);
    } 
    else if(tag == (u32)MAKEDWORD('R','I','F','F')){
        std::cout << "\e[1;36m[3DS] \e[38;5;236m" << "wav file: " << get_filename(fileName) << std::endl;
        loadwav(fileName, &sound);
    }
    else if(loadmp3(fileName, &sound) == 1){
        std::cout << "\e[1;36m[3DS] \e[38;5;236m" << "mp3 file: " << get_filename(fileName) << std::endl;
    }
    else{
        std::cout << "\e[1;36m[3DS] \e[38;5;236m" << "no. file: " << get_filename(fileName) << std::endl;
    }
    std::cout << "\e[1;36m[3DS] \e[38;5;236m" << Global.totalNumOfSamples * 2 << " bytes loaded total in audio memory" << std::endl;
    return sound;
}