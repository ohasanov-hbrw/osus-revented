#include "hitobjectdefinition.hpp"
#include "meshslider.hpp"
#include "rlgl.h"
#include <climits>

#if !defined(THREEDS_BUILD) && defined(MSAA_RENDER)
#include "msaaRenderTexture.hpp"
#endif


class Slider : public HitObject{
    public:
        friend class SkinScaleMenu;
        Slider(HitObjectData data);

        void init() override; 
        void render() override;
        void update() override;
        void dead_update() override;
        void dead_render() override;
        void deinit() override; 
        void unloadTextures();

        std::vector<Vector2> renderPoints; 
        std::vector<Vector2> edgePoints; 

        float lastBallAngle = 0.0f;
        bool lastBallFlip = false;
        int lastBallFrame = 0;
        bool hideApproachCircle = false;
        // need to add animation framerate too

        double position = 0;

        Vector2 extraPosition;
        Vector2 lastPosition;

        int demoPuan = 0;
        int calPos = 0;
        int curRepeat = 0;
        int last = 0;
        int lastblack = 0;

        float texSizeXoffset = 0.0f;
        float texSizeYoffset = 0.0f;

        bool is_hit_at_first = false;
        bool is_hit_at_end = false;
        bool state = true;
        bool repeat = false;
        bool repeat2 = false;
        bool earlyhit = false;
        bool playtick = false;
        bool readyToDelete = false;
        bool durationNull = false;

    private:
    MeshSliderCache meshCache;
    void renderMeshBody(float alpha, bool recompute);
    float meshSnakeStart = 0.0f;
    float meshSnakeEnd = 1.0f;
    #if !defined(THREEDS_BUILD) && defined(MSAA_RENDER)
        MSAARenderTexture sliderTexture;
    #else
        RenderTexture2D sliderTexture; 
        #endif
        Shader shdrOutline;

        double sliderDuration;
        double currentDuration;
        double time;
        
        std::vector<int> tickPositions;
        std::vector<int> tickclicked;
        std::vector<int> reverseclicked;

        unsigned int VAO;

        int sliderTextureReadyForMipmaps = 0;
        int ticks;
        int ticknumber = 0;
        int reversenumber = 0;

        float timer;
        float minX = static_cast<float>(INT_MAX), minY = static_cast<float>(INT_MAX), maxX = INT_MIN, maxY = INT_MIN;

        bool inSlider = false;
        float followAnim = 0.0f;
};