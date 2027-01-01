# Keep SDL2 Java bridge classes invoked via JNI from libSDL2.so
-keep class org.libsdl.app.** { *; }
-keepclassmembers class org.libsdl.app.** { *; }

# Keep NotepadActivity and NotepadInputConnection methods invoked via JNI from libcpp_notepad.so
-keep class com.isha.cppnotepad.NotepadActivity { *; }
-keep class com.isha.cppnotepad.NotepadInputConnection { *; }
-keepclassmembers class com.isha.cppnotepad.** {
    native <methods>;
}
