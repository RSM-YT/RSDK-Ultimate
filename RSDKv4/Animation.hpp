#ifndef ANIMATION_H
#define ANIMATION_H

#define ANIFILE_COUNT     (0x400)
#define ANIMATION_COUNT   (0x400)
#if RETRO_VANILLA_LIKE
#define SPRITEFRAME_COUNT (0x1000)
#else
#define SPRITEFRAME_COUNT (0x2400)
#endif

#define HITBOX_COUNT     (0x20)
#define HITBOX_DIR_COUNT (0x8)

enum AnimRotationFlags { ROTSTYLE_NONE, ROTSTYLE_FULL, ROTSTYLE_45DEG, ROTSTYLE_STATICFRAMES };
enum AnimationScope { SCOPE_GLOBAL, SCOPE_STAGE };

struct AnimationFile {
    char fileName[0x100];
    int animCount;
    int aniListOffset;
    int hitboxListOffset;
    int frameListOffset;
    int frameCapacity;
    int listCapacity;
    int scope;
    bool isDynamic;
};

struct SpriteAnimation {
    char name[16];
    byte frameCount;
    byte speed;
    byte loopPoint;
    byte rotationStyle;
    int frameListOffset;
};

struct SpriteFrame {
    int sprX;
    int sprY;
    int width;
    int height;
    int pivotX;
    int pivotY;
    byte sheetID;
    byte hitboxID;
};

struct Hitbox {
    sbyte left[HITBOX_DIR_COUNT];
    sbyte top[HITBOX_DIR_COUNT];
    sbyte right[HITBOX_DIR_COUNT];
    sbyte bottom[HITBOX_DIR_COUNT];
};

struct Entity;
struct ObjectScript;

extern AnimationFile animationFileList[ANIFILE_COUNT];
extern AnimationFile defaultAnimationFile;
extern int animationFileCount;

extern SpriteFrame scriptFrames[SPRITEFRAME_COUNT];
extern int scriptFrameCount;

extern SpriteFrame animFrames[SPRITEFRAME_COUNT];
extern int animFrameCount;
extern SpriteAnimation animationList[ANIMATION_COUNT];
extern int animationCount;
extern Hitbox hitboxList[HITBOX_COUNT];
extern int hitboxCount;

bool LoadAnimationFile(const char *filePath);
void ClearAnimationData();

AnimationFile *AddAnimationFile(const char *filePath);
int LoadSpriteAnimation2(const char *filePath, int scope);
int CreateSpriteAnimation(const char *identifier, int frameCount, int listCount, int scope);
AnimationFile *GetAnimationFileForEntity(const ObjectScript *objectScript, const Entity *entity);
Hitbox *GetAnimationHitboxForEntity(const ObjectScript *objectScript, const Entity *entity);
void SetSpriteAnimation(int aniFrames, int listID, Entity *animator, bool forceApply, int frameID);

inline AnimationFile *GetDefaultAnimationRef() { return &defaultAnimationFile; }

void ProcessObjectAnimation(void *objScr, void *ent);

#endif // !ANIMATION_H
