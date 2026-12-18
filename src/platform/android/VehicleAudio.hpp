#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <cstddef>
#include <cstdint>

class VehicleAudio {
public:
    VehicleAudio()=default;
    ~VehicleAudio(){shutdown();}
    VehicleAudio(const VehicleAudio&)=delete;
    VehicleAudio& operator=(const VehicleAudio&)=delete;
    bool initialize() noexcept {
        if(playerObject_)return true;
        if(slCreateEngine(&engineObject_,0,nullptr,0,nullptr,nullptr)!=SL_RESULT_SUCCESS)return false;
        if((*engineObject_)->Realize(engineObject_,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS)return false;
        if((*engineObject_)->GetInterface(engineObject_,SL_IID_ENGINE,&engine_)!=SL_RESULT_SUCCESS)return false;
        if((*engine_)->CreateOutputMix(engine_,&outputMixObject_,0,nullptr,nullptr)!=SL_RESULT_SUCCESS)return false;
        if((*outputMixObject_)->Realize(outputMixObject_,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS)return false;
        SLDataLocator_AndroidSimpleBufferQueue queueLocator={SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE,2};
        SLDataFormat_PCM format={SL_DATAFORMAT_PCM,2,SL_SAMPLINGRATE_44_1,SL_PCMSAMPLEFORMAT_FIXED_16,
            SL_PCMSAMPLEFORMAT_FIXED_16,SL_SPEAKER_FRONT_LEFT|SL_SPEAKER_FRONT_RIGHT,SL_BYTEORDER_LITTLEENDIAN};
        SLDataSource source={&queueLocator,&format};
        SLDataLocator_OutputMix outputLocator={SL_DATALOCATOR_OUTPUTMIX,outputMixObject_};
        SLDataSink sink={&outputLocator,nullptr};
        const SLInterfaceID ids[]={SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
        const SLboolean required[]={SL_BOOLEAN_TRUE};
        if((*engine_)->CreateAudioPlayer(engine_,&playerObject_,&source,&sink,1,ids,required)!=SL_RESULT_SUCCESS)return false;
        if((*playerObject_)->Realize(playerObject_,SL_BOOLEAN_FALSE)!=SL_RESULT_SUCCESS)return false;
        if((*playerObject_)->GetInterface(playerObject_,SL_IID_PLAY,&play_)!=SL_RESULT_SUCCESS)return false;
        if((*playerObject_)->GetInterface(playerObject_,SL_IID_ANDROIDSIMPLEBUFFERQUEUE,&queue_)!=SL_RESULT_SUCCESS)return false;
        if((*queue_)->RegisterCallback(queue_,&VehicleAudio::callback,this)!=SL_RESULT_SUCCESS)return false;
        fillBuffer(buffers_[0]);fillBuffer(buffers_[1]);
        if((*queue_)->Enqueue(queue_,buffers_[0].data(),static_cast<SLuint32>(sizeof(buffers_[0])))!=SL_RESULT_SUCCESS)return false;
        if((*queue_)->Enqueue(queue_,buffers_[1].data(),static_cast<SLuint32>(sizeof(buffers_[1])))!=SL_RESULT_SUCCESS)return false;
        bufferIndex_=0;
        return (*play_)->SetPlayState(play_,SL_PLAYSTATE_PLAYING)==SL_RESULT_SUCCESS;
    }
    void update(float rpm,float slip,float throttle,float impact) noexcept {
        engineRpm_.store(std::clamp(rpm,650.0f,7200.0f),std::memory_order_relaxed);
        tireSlip_.store(std::clamp(slip,0.0f,1.0f),std::memory_order_relaxed);
        throttle_.store(std::clamp(throttle,0.0f,1.0f),std::memory_order_relaxed);
        if(impact>0.0f)impact_.store(std::max(impact_.load(std::memory_order_relaxed),
            std::clamp(impact,0.0f,1.0f)),std::memory_order_relaxed);
    }
    void shutdown() noexcept {
        if(playerObject_){(*playerObject_)->Destroy(playerObject_);playerObject_=nullptr;}
        queue_=nullptr;play_=nullptr;
        if(outputMixObject_){(*outputMixObject_)->Destroy(outputMixObject_);outputMixObject_=nullptr;}
        if(engineObject_){(*engineObject_)->Destroy(engineObject_);engineObject_=nullptr;}
        engine_=nullptr;
    }
private:
    static constexpr std::size_t frames=1024;
    using Buffer=std::array<std::int16_t,frames*2>;
    static void callback(SLAndroidSimpleBufferQueueItf,void* context) noexcept {
        auto* self=static_cast<VehicleAudio*>(context);
        if(!self||!self->queue_)return;
        Buffer& buffer=self->buffers_[self->bufferIndex_];
        self->bufferIndex_=(self->bufferIndex_+1U)%self->buffers_.size();
        self->fillBuffer(buffer);
        (*self->queue_)->Enqueue(self->queue_,buffer.data(),static_cast<SLuint32>(sizeof(buffer)));
    }
    void fillBuffer(Buffer& buffer) noexcept {
        constexpr float sampleRate=44100.0f,pi=3.14159265358979323846f;
        const float rpm=engineRpm_.load(std::memory_order_relaxed);
        const float slip=tireSlip_.load(std::memory_order_relaxed);
        const float throttle=throttle_.load(std::memory_order_relaxed);
        float impact=impact_.exchange(0.0f,std::memory_order_relaxed);
        const float engineFrequency=std::clamp(rpm/60.0f*1.55f,18.0f,190.0f);
        const float squealFrequency=680.0f+slip*620.0f;
        for(std::size_t i=0;i<frames;++i) {
            const float engine=std::sin(enginePhase_)*(.075f+throttle*.055f)+
                std::sin(enginePhase_*2.0f)*(.020f+throttle*.014f);
            const float squeal=std::sin(tirePhase_)*slip*0.13f;
            const float thump=impact*std::sin(impactPhase_)*0.17f;
            const auto value=static_cast<std::int16_t>(std::clamp(engine+squeal+thump,-0.42f,0.42f)*32767.0f);
            buffer[i*2U]=value;buffer[i*2U+1U]=value;
            enginePhase_+=2.0f*pi*engineFrequency/sampleRate;
            tirePhase_+=2.0f*pi*squealFrequency/sampleRate;
            impactPhase_+=0.27f;impact*=0.992f;
            if(enginePhase_>2.0f*pi)enginePhase_-=2.0f*pi;
            if(tirePhase_>2.0f*pi)tirePhase_-=2.0f*pi;
        }
    }
    SLObjectItf engineObject_{nullptr},outputMixObject_{nullptr},playerObject_{nullptr};
    SLEngineItf engine_{nullptr};
    SLPlayItf play_{nullptr};
    SLAndroidSimpleBufferQueueItf queue_{nullptr};
    std::array<Buffer,2> buffers_{};
    std::size_t bufferIndex_{0};
    float enginePhase_{0},tirePhase_{0},impactPhase_{0};
    std::atomic<float> engineRpm_{850},tireSlip_{0},throttle_{0},impact_{0};
};
