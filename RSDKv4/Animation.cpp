#include "RetroEngine.hpp"

#include <string>
#include <vector>

AnimationFile animationFileList[ANIFILE_COUNT];
AnimationFile defaultAnimationFile;
int animationFileCount = 0;

SpriteFrame scriptFrames[SPRITEFRAME_COUNT];
int scriptFrameCount = 0;

SpriteFrame animFrames[SPRITEFRAME_COUNT];
int animFrameCount = 0;
SpriteAnimation animationList[ANIMATION_COUNT];
int animationCount = 0;
Hitbox hitboxList[HITBOX_COUNT];
int hitboxCount = 0;

namespace
{

std::vector<std::string> globalSpriteAnimationPaths;

struct GlobalSpriteAnimation {
    std::string identifier;
    int frameCount;
    int listCount;
};

std::vector<GlobalSpriteAnimation> globalSpriteAnimations;

AnimationFile *AddAnimationFileFromPath(const char *filePath)
{
    if (!filePath || !*filePath || StrLength(filePath) >= sizeof(animationFileList[0].fileName))
        return NULL;

    for (int i = 0; i < animationFileCount; ++i) {
        if (StrComp(animationFileList[i].fileName, filePath))
            return &animationFileList[i];
    }

    if (animationFileCount >= ANIFILE_COUNT)
        return NULL;

    AnimationFile *animFile = &animationFileList[animationFileCount];
    StrCopy(animFile->fileName, filePath);
    if (!LoadAnimationFile(filePath)) {
        MEM_ZERO(*animFile);
        return NULL;
    }

    ++animationFileCount;
    return animFile;
}

int CreateSpriteAnimationInternal(const char *identifier, int frameCount, int listCount, int scope)
{
    if (!identifier || !*identifier || StrLength(identifier) + sizeof("@dynamic:") > sizeof(animationFileList[0].fileName)
        || frameCount <= 0 || listCount <= 0 || (scope != SCOPE_GLOBAL && scope != SCOPE_STAGE)) {
        PrintLog("Invalid CreateSpriteAnimation arguments.");
        return -1;
    }

    const std::string key = std::string("@dynamic:") + identifier;
    for (int i = 0; i < animationFileCount; ++i) {
        AnimationFile &existing = animationFileList[i];
        if (StrComp(existing.fileName, key.c_str())) {
            if (!existing.isDynamic || existing.frameCapacity != frameCount || existing.listCapacity != listCount
                || existing.scope != scope) {
                PrintLog("Sprite animation identifier '%s' already exists with different settings.", identifier);
                return -1;
            }
            return i;
        }
    }

    if (animationFileCount >= ANIFILE_COUNT || frameCount > SPRITEFRAME_COUNT - animFrameCount
        || listCount > ANIMATION_COUNT - animationCount) {
        PrintLog("Insufficient capacity to create sprite animation '%s'.", identifier);
        return -1;
    }

    const int animationFileID = animationFileCount++;
    AnimationFile &animFile = animationFileList[animationFileID];
    MEM_ZERO(animFile);
    StrCopy(animFile.fileName, key.c_str());
    animFile.aniListOffset = animationCount;
    animFile.frameListOffset = animFrameCount;
    animFile.frameCapacity = frameCount;
    animFile.listCapacity = listCount;
    animFile.scope = scope;
    animFile.isDynamic = true;

    for (int i = 0; i < listCount; ++i)
        MEM_ZERO(animationList[animationCount + i]);
    for (int i = 0; i < frameCount; ++i)
        MEM_ZERO(animFrames[animFrameCount + i]);

    animationCount += listCount;
    animFrameCount += frameCount;
    return animationFileID;
}

} // namespace

bool LoadAnimationFile(const char *filePath)
{
    FileInfo info;
    if (!LoadFile(filePath, &info))
        return false;

    byte fileBuffer = 0;
    char strBuf[0x21];
    byte sheetIDs[0x18];
    sheetIDs[0] = 0;

    byte sheetCount = 0;
    FileRead(&sheetCount, 1);

    for (int s = 0; s < sheetCount; ++s) {
        FileRead(&fileBuffer, 1);
        if (fileBuffer) {
            int i = 0;
            for (; i < fileBuffer; ++i) FileRead(&strBuf[i], 1);
            strBuf[i] = 0;
            GetFileInfo(&info);
            CloseFile();
            sheetIDs[s] = AddGraphicsFile(strBuf);
            SetFileInfo(&info);
        }
    }

    byte animCount = 0;
    FileRead(&animCount, 1);
    AnimationFile *animFile = &animationFileList[animationFileCount];
    animFile->animCount     = animCount;
    animFile->aniListOffset = animationCount;

    for (int a = 0; a < animCount; ++a) {
        SpriteAnimation *anim = &animationList[animationCount++];
        anim->frameListOffset = animFrameCount;
        FileRead(&fileBuffer, 1);
        FileRead(anim->name, fileBuffer);
        anim->name[fileBuffer] = 0;
        FileRead(&anim->frameCount, 1);
        FileRead(&anim->speed, 1);
        FileRead(&anim->loopPoint, 1);
        FileRead(&anim->rotationStyle, 1);

        for (int j = 0; j < anim->frameCount; ++j) {
            SpriteFrame *frame = &animFrames[animFrameCount++];
            FileRead(&frame->sheetID, 1);
            frame->sheetID = sheetIDs[frame->sheetID];
            FileRead(&frame->hitboxID, 1);
            FileRead(&fileBuffer, 1);
            frame->sprX = fileBuffer;
            FileRead(&fileBuffer, 1);
            frame->sprY = fileBuffer;
            FileRead(&fileBuffer, 1);
            frame->width = fileBuffer;
            FileRead(&fileBuffer, 1);
            frame->height = fileBuffer;

            sbyte buffer = 0;
            FileRead(&buffer, 1);
            frame->pivotX = buffer;
            FileRead(&buffer, 1);
            frame->pivotY = buffer;
        }

        // 90 Degree (Extra rotation Frames) rotation
        if (anim->rotationStyle == ROTSTYLE_STATICFRAMES)
            anim->frameCount >>= 1;
    }

    animFile->hitboxListOffset = hitboxCount;
    FileRead(&fileBuffer, 1);
    for (int i = 0; i < fileBuffer; ++i) {
        Hitbox *hitbox = &hitboxList[hitboxCount++];
        for (int d = 0; d < HITBOX_DIR_COUNT; ++d) {
            FileRead(&hitbox->left[d], 1);
            FileRead(&hitbox->top[d], 1);
            FileRead(&hitbox->right[d], 1);
            FileRead(&hitbox->bottom[d], 1);
        }
    }

    CloseFile();
    return true;
}

void ClearAnimationData()
{
    for (int f = 0; f < SPRITEFRAME_COUNT; ++f) MEM_ZERO(scriptFrames[f]);
    for (int f = 0; f < SPRITEFRAME_COUNT; ++f) MEM_ZERO(animFrames[f]);
    for (int h = 0; h < HITBOX_COUNT; ++h) MEM_ZERO(hitboxList[h]);
    for (int a = 0; a < ANIMATION_COUNT; ++a) MEM_ZERO(animationList[a]);
    for (int a = 0; a < ANIFILE_COUNT; ++a) MEM_ZERO(animationFileList[a]);
    MEM_ZERO(defaultAnimationFile);

    scriptFrameCount   = 0;
    animFrameCount     = 0;
    animationCount     = 0;
    animationFileCount = 0;
    hitboxCount        = 0;

    for (const std::string &path : globalSpriteAnimationPaths) {
        if (!AddAnimationFileFromPath(path.c_str()))
            PrintLog("Failed to reload global sprite animation '%s'.", path.c_str());
    }
    for (const GlobalSpriteAnimation &animation : globalSpriteAnimations) {
        if (CreateSpriteAnimationInternal(animation.identifier.c_str(), animation.frameCount, animation.listCount, SCOPE_GLOBAL) < 0)
            PrintLog("Failed to reload global sprite animation '%s'.", animation.identifier.c_str());
    }
}

AnimationFile *AddAnimationFile(const char *filePath)
{
    if (!filePath || !*filePath)
        return NULL;

    const std::string path = std::string("Data/Animations/") + filePath;
    return AddAnimationFileFromPath(path.c_str());
}

int LoadSpriteAnimation2(const char *filePath, int scope)
{
    if (!filePath || !*filePath || (scope != SCOPE_GLOBAL && scope != SCOPE_STAGE)) {
        PrintLog("Invalid LoadSpriteAnimation2 arguments.");
        return -1;
    }

    const std::string path  = std::string("Data/Sprites/") + filePath;
    AnimationFile *animFile = AddAnimationFileFromPath(path.c_str());
    if (!animFile) {
        PrintLog("Failed to load sprite animation '%s'.", filePath);
        return -1;
    }

    if (scope == SCOPE_GLOBAL) {
        bool alreadyRegistered = false;
        for (const std::string &globalPath : globalSpriteAnimationPaths) {
            if (globalPath == path) {
                alreadyRegistered = true;
                break;
            }
        }
        if (!alreadyRegistered)
            globalSpriteAnimationPaths.push_back(path);
    }

    return static_cast<int>(animFile - animationFileList);
}

int CreateSpriteAnimation(const char *identifier, int frameCount, int listCount, int scope)
{
    const int animationFileID = CreateSpriteAnimationInternal(identifier, frameCount, listCount, scope);
    if (animationFileID < 0 || scope != SCOPE_GLOBAL)
        return animationFileID;

    for (const GlobalSpriteAnimation &animation : globalSpriteAnimations) {
        if (animation.identifier == identifier)
            return animationFileID;
    }
    globalSpriteAnimations.push_back({ identifier, frameCount, listCount });
    return animationFileID;
}

AnimationFile *GetAnimationFileForEntity(const ObjectScript *objectScript, const Entity *entity)
{
    if (entity && entity->animFile)
        return entity->animFile;
    return objectScript ? objectScript->animFile : NULL;
}

Hitbox *GetAnimationHitboxForEntity(const ObjectScript *objectScript, const Entity *entity)
{
    AnimationFile *animFile = GetAnimationFileForEntity(objectScript, entity);
    if (!animFile || !entity || entity->animation >= animFile->animCount)
        return &hitboxList[0];

    SpriteAnimation *animation = &animationList[animFile->aniListOffset + entity->animation];
    if (entity->frame >= animation->frameCount)
        return &hitboxList[0];

    const int frameIndex = animation->frameListOffset + entity->frame;
    if (frameIndex < 0 || frameIndex >= animFrameCount)
        return &hitboxList[0];

    const int hitboxIndex = animFile->hitboxListOffset + animFrames[frameIndex].hitboxID;
    if (hitboxIndex < 0 || hitboxIndex >= hitboxCount || hitboxIndex >= HITBOX_COUNT)
        return &hitboxList[0];
    return &hitboxList[hitboxIndex];
}

void SetSpriteAnimation(int aniFrames, int listID, Entity *animator, bool forceApply, int frameID)
{
    if (!animator)
        return;

    if (aniFrames < 0 || aniFrames >= animationFileCount || aniFrames >= ANIFILE_COUNT
        || !animationFileList[aniFrames].fileName[0]) {
        animator->animFile = &defaultAnimationFile;
        animator->animation = 0;
        animator->prevAnimation = 0;
        animator->frame = 0;
        animator->animationTimer = 0;
        animator->animationSpeed = 0;
        return;
    }

    AnimationFile *animFile = &animationFileList[aniFrames];
    if (listID < 0 || listID >= animFile->animCount)
        return;

    SpriteAnimation *animation = &animationList[animFile->aniListOffset + listID];
    if (frameID < 0 || frameID >= animation->frameCount)
        return;

    AnimationFile *currentAnimFile = GetAnimationFileForEntity(&objectScriptList[animator->type], animator);
    if (!forceApply && currentAnimFile == animFile && animator->animation == listID)
        return;

    animator->animFile = animFile;
    animator->animation = static_cast<ushort>(listID);
    animator->prevAnimation = static_cast<ushort>(listID);
    animator->frame = static_cast<byte>(frameID);
    animator->animationTimer = 0;
    animator->animationSpeed = 0;
}

void ProcessObjectAnimation(void *objScr, void *ent)
{
    ObjectScript *objectScript = (ObjectScript *)objScr;
    Entity *entity             = (Entity *)ent;
    AnimationFile *animFile    = GetAnimationFileForEntity(objectScript, entity);
    if (!animFile || entity->animation >= animFile->animCount)
        return;

    SpriteAnimation *sprAnim = &animationList[animFile->aniListOffset + entity->animation];
    if (sprAnim->frameCount == 0)
        return;

    if (entity->animationSpeed <= 0) {
        entity->animationTimer += sprAnim->speed;
    }
    else {
        if (entity->animationSpeed > 0xF0)
            entity->animationSpeed = 0xF0;
        entity->animationTimer += entity->animationSpeed;
    }

    if (entity->animation != entity->prevAnimation) {
        entity->prevAnimation  = entity->animation;
        entity->frame          = 0;
        entity->animationTimer = 0;
        entity->animationSpeed = 0;
    }

    if (entity->animationTimer >= 0xF0) {
        entity->animationTimer -= 0xF0;
        ++entity->frame;
    }

    if (entity->frame >= sprAnim->frameCount)
        entity->frame = sprAnim->loopPoint;
}