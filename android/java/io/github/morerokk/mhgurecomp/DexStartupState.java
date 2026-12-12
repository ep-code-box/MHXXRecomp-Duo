package io.github.morerokk.mhgurecomp;

/** A loaded save file alone must not expose stale gameplay panels before the local player exists. */
final class DexStartupState {
    private int samples;
    private boolean entered;
    boolean sample(boolean playerReady){
        boolean before=entered;
        if(!entered){samples=playerReady?samples+1:0;if(samples>=2)entered=true;}
        return before!=entered;
    }
    boolean entered(){return entered;}
    boolean waiting(boolean saveLoaded){return !entered||!saveLoaded;}
}
