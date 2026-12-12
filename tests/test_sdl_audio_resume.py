#!/usr/bin/env python3
"""Fault-inject the actual pinned SDL resume functions, before and after our patch."""
from pathlib import Path
import subprocess, tarfile, tempfile
ROOT=Path(__file__).resolve().parents[1]
def function(source,name):
    start=source.index('static ',source.index(name)-32)
    begin=source.index('{',start);depth=1;end=begin+1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]
STUB=r'''
#include <stdbool.h>
#include <stdio.h>
typedef int aaudio_result_t;
typedef int AAudioStream;
#define AAUDIO_OK 0
#define LOGI(...) ((void)0)
#define SDL_FUNCTION __func__
struct SDL_PrivateAudioData { AAudioStream *stream; int error_callback_triggered; int *semaphore; };
typedef struct { struct SDL_PrivateAudioData *hidden; } SDL_AudioDevice;
static int result, starts, wakes;
static int start(AAudioStream *s){starts++;return result;}
static const char *error_text(int e){return "test error";}
static struct { int (*AAudioStream_requestStart)(AAudioStream*);const char *(*AAudio_convertResultToText)(int); } ctx={start,error_text};
static void SDL_SetAtomicInt(int *p,int n){*p=n;}
static void SDL_SignalSemaphore(int *p){wakes++;}
static bool SDL_SetError(const char *fmt,...){return false;}
'''
MAIN=r'''
int main(void){
 AAudioStream stream=1;int sem=0;struct SDL_PrivateAudioData hidden={&stream,0,&sem};SDL_AudioDevice device={&hidden};
 result=0;ResumeOneDevice(&device,NULL);if(starts!=1||wakes||hidden.error_callback_triggered)return 2;
 result=-899;ResumeOneDevice(&device,NULL);if(hidden.error_callback_triggered!=-899||wakes!=1){fputs("restart error did not wake SDL recovery\n",stderr);return 1;}
 result=-895;ResumeOneDevice(&device,NULL);if(hidden.error_callback_triggered!=-895||wakes!=2)return 3;
 hidden.stream=NULL;ResumeOneDevice(&device,NULL);if(starts!=3||wakes!=2)return 4;
 device.hidden=NULL;ResumeOneDevice(&device,NULL);if(starts!=3||wakes!=2)return 5;
 return 0;
}
'''
def check(source,path):
    c=path.with_suffix('.c');c.write_text(STUB+'\n'+function(source,'static void AAUDIO_errorCallback')+'\n'+function(source,'static bool ResumeOneDevice')+'\n'+MAIN)
    subprocess.run(['clang','-O2',str(c),'-o',str(path)],check=True)
    return subprocess.run([str(path)],capture_output=True,text=True)
with tempfile.TemporaryDirectory(prefix='sdl-resume-') as tmp:
    tmp=Path(tmp);file=tmp/'src/audio/aaudio/SDL_aaudio.c';file.parent.mkdir(parents=True)
    with tarfile.open(ROOT/'third_party/sdl3/SDL3-3.4.18.tar.gz') as archive:
        name=next(n for n in archive.getnames() if n.endswith('/src/audio/aaudio/SDL_aaudio.c'))
        file.write_bytes(archive.extractfile(name).read())
    baseline=check(file.read_text(),tmp/'baseline')
    assert baseline.returncode==1,baseline.stderr
    subprocess.run(['patch','-s','-d',str(tmp),'-p1','-i',str(ROOT/'third_party/sdl3/patches/aaudio-resume-recovery.patch')],check=True)
    patched=check(file.read_text(),tmp/'patched')
    assert patched.returncode==0,patched.stderr
    print('PASS: original restart failure reproduced; patched errors flag and wake SDL recovery; success and absent devices unchanged')
