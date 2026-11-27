@echo off
if exist MotionGL\build rmdir /s /q MotionGL\build

cmake -S MotionGL -B MotionGL\build -G "MinGW Makefiles" -DCMAKE_MAKE_PROGRAM="C:/Users/I3anan4ik/gcc/bin/make.exe" -DMOTIONGL_FORCE_FETCH_GLFW=ON

cmake --build MotionGL\build --parallel