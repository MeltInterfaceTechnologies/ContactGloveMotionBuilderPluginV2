// MotionBuilder library entry point.

#include <fbsdk/fbsdk.h>

FBLibraryDeclare(ContactGloveV2)
{
    FBLibraryRegister(ContactGloveV2Device);
    FBLibraryRegister(ContactGloveV2Layout);
}
FBLibraryDeclareEnd;

bool FBLibrary::LibInit() { return true; }
bool FBLibrary::LibOpen() { return true; }
bool FBLibrary::LibReady() { return true; }
bool FBLibrary::LibClose() { return true; }
bool FBLibrary::LibRelease() { return true; }
