# TERRA Engine v1.4 — packaging fix

## MUAMMO (skrinshotdan): APK 265 KB
C++20 dvigatel + libc++_static bilan libterra.so 1.5-3 MB bo'ladi.
265 KB APK ichiga u joylashmaydi -> APK'da lib/arm64-v8a/libterra.so YO'Q.
NativeActivity System.loadLibrary("terra") chaqiradi, kutubxona topilmaydi,
UnsatisfiedLinkError -> Activity darhol yopiladi. Bu KOD emas, PAKETLASH xatosi.

## Tekshirish (telefonda)
ZArchiver yoki MT Manager bilan APK'ni arxiv sifatida oching:
  lib/arm64-v8a/libterra.so   <- bormi? hajmi?
Yo'q bo'lsa diagnoz tasdiqlanadi. Yoki shu sahifadagi APK Inspektor'dan foydalaning.

## v1.4 tuzatishlari
1. CMakeLists.txt: GLOB o'rniga ANIQ fayl ro'yxati. Har bir fayl mavjudligi
   tekshiriladi, yo'q bo'lsa FATAL_ERROR. ABI arm64-v8a bo'lmasa FATAL_ERROR.
   POST_BUILD da kutubxona yo'li chop etiladi.
2. app/build.gradle: verifyTerraNative — assemble'dan keyin APK ZipFile bilan
   ochiladi; lib/arm64-v8a/libterra.so yo'q yoki < 300 KB bo'lsa build FAIL.
   ANDROID_STL=c++_static, abiFilters arm64-v8a, useLegacyPackaging true.
3. AndroidManifest.xml: android:icon="@drawable/ic_launcher" (yangi vektor ikon).
   extractNativeLibs="true", lib_name="terra" (CMake target bilan bir xil).
4. res/drawable/ic_launcher.xml: YANGI — TERRA tog' + quyosh vektori.
   Yangi APK o'rnatilganda ikon o'zgaradi: to'g'ri paket o'rnatilganining isboti.
5. .github/workflows/build.yml: settings.gradle qayerda bo'lsa o'sha ildizni
   topadi (src_project/ bo'lsa ham). APK AUDIT bosqichi unzip -l bilan
   lib/ tarkibini chop etadi va libterra.so yo'q bo'lsa build'ni yiqitadi.

## Muhim: bitta workflow qoldiring
Repo'da avtomatik generatsiya qilingan android-build.yml ni o'chiring:
    git rm .github/workflows/android-build.yml
U fayllarni qayta yozib, CMake bosqichini tushirib qoldirmoqda.

## v1.3 (saqlangan): startup hardened
GLES 3.2->3.0 shader fallback, EGL 3 config x 3 kontekst, ShadowMap/HDR FBO
fallback, PBR->sodda shader, SAFE MODE (Activity yopilmaydi), ekran HUD.
Bular kutubxona YUKLANGANDAN KEYIN ishlaydi.

## v1.2: ALooper_pollOnce, glDrawBuffers
## v1.1: setup-android olib tashlandi (Google 'tools' paketini to'xtatdi)

## Qurish
    gradle assembleRelease --no-daemon --stacktrace
    adb install -r app/build/outputs/apk/release/app-release.apk
    adb logcat -s TERRA

Logda "TERRA VERIFY: libterra.so = N bayt" chiqishi shart. APK 1.5 MB+ bo'lsin.
