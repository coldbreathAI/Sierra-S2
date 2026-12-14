#include "AEStreamThread.h"
#include "AEAudioUtility.h"
#include "AEStreamingChannel.h"
#include "AETrackLoader.h"
#include "AEStreamingDecoder.h"
#include "AEVorbisDecoder.h"

#include "AEUserRadioTrackManager.h"

// IsForeground (Android's has IsForegroundApp in its place)
#include "../win/osw.h"

// The numbers left bare in this file (#4452): the thread's 5 ms service period and its 100 ms sleep a loop

CAEStreamThread::CAEStreamThread()
    : m_thread(NULL), m_pStreamingChannel(NULL), m_pTrackLoader(NULL), m_bInitialised(false), m_bActive(false)
{
}

CAEStreamThread::~CAEStreamThread()
{
    DeleteCriticalSection(&m_mutex);
}

// unlike Android's, it doesn't test for the streaming channel, and it starts the thread suspended
bool CAEStreamThread::Initialise(CAEStreamingChannel *pStreamingChannel)
{
    m_bActive = false;
    m_bNeedService = false;
    m_bInvalidTrack = false;
    m_bShouldStop = false;

    m_playingTrackID = pStreamingChannel->GetPlayingTrackID();
    m_playTime = pStreamingChannel->GetPlayTime();
    m_activeTrackID = pStreamingChannel->GetActiveTrackID();
    m_trackLengthMs = pStreamingChannel->GetLength();

    m_thread = CreateThread(NULL, 0, MainLoop, this, CREATE_SUSPENDED, &field_4);
    if (!m_thread || m_thread == INVALID_HANDLE_VALUE)
        return false;
    SetThreadPriority(m_thread, THREAD_PRIORITY_NORMAL);
    InitializeCriticalSection(&m_mutex);

    m_pStreamingChannel = pStreamingChannel;

    m_pTrackLoader = new CAETrackLoader;
    m_pTrackLoader->Initialise();

    m_bInitialised = true;
    return true;
}

void CAEStreamThread::Start()
{
    m_bActive = true;
    ResumeThread(m_thread);
}

void CAEStreamThread::Stop()
{
    if (!m_bInitialised)
        return;
#if defined(__GNUC__)
    __atomic_store_n(&m_bActive, false, __ATOMIC_RELEASE);
#else
    m_bActive = false;
#endif

    // A suspended worker must get to the loop condition, including after nested pauses.
    DWORD previous;
    do
        previous = ResumeThread(m_thread);
    while (previous > 1 && previous != (DWORD)-1);
}

void CAEStreamThread::Pause()
{
    SuspendThread(m_thread);
}

void CAEStreamThread::Resume()
{
    ResumeThread(m_thread);
}

void CAEStreamThread::WaitForExit()
{
    if (!m_bInitialised || WaitForSingleObject(m_thread, INFINITE) != WAIT_OBJECT_0)
        return;
    CloseHandle(m_thread);
    m_thread = NULL;
    m_bInitialised = false;

    // Service opens and seeks tracks outside m_mutex. Only the end of MainLoop
    // guarantees that neither GetDataStream call still uses the lookup tables.
    delete m_pTrackLoader;
    m_pTrackLoader = NULL;
}

// Android's Check is inlined here without its mutex, and the foreground flags it declares are used: the stream pauses
// while the game is in the background, and plays again when it comes back
DWORD WINAPI CAEStreamThread::MainLoop(void *pData)
{
    CAEStreamThread *_this = (CAEStreamThread *)pData;
    UInt32 lastTime, now;

    bool wasForeground = true, Foreground, wasPlaying = false;

#if defined(__GNUC__)
    while (__atomic_load_n(&_this->m_bActive, __ATOMIC_ACQUIRE))
#else
    while (_this->m_bActive)
#endif
    {
        Foreground = IsForeground();

        if (Foreground)
        {
            if (!wasForeground && wasPlaying)
                _this->m_pStreamingChannel->Play(0, 0, 1.0f);

            lastTime = (UInt32)CAEAudioUtility::GetCurrentTimeInMilliseconds();
            _this->Service();
            _this->m_pStreamingChannel->Service();
            now = (UInt32)CAEAudioUtility::GetCurrentTimeInMilliseconds();

            if (now - lastTime < 5)
                Sleep(5 - (now - lastTime));
        }
        else if (wasForeground)
        {
            if (_this->m_pStreamingChannel->IsBufferPlaying())
            {
                _this->m_pStreamingChannel->Pause();
                wasPlaying = true;
            }
            else
                wasPlaying = false;
        }

        wasForeground = Foreground;
#ifdef __SWITCH__
        if (!Foreground)
            Sleep(100);
#else
        Sleep(100);
#endif
    }

    return 0;
}

// unlike Android's, it doesn't test IsRemovedTrack first
void CAEStreamThread::PlayTrack(unsigned int TrackID, int NextTrackID, unsigned int StartOffsetMs, char TrackFlags,
                                bool bUserTrack, bool bUserNextTrack)
{
    EnterCriticalSection(&m_mutex);

    if (m_pStreamingChannel->GetPlayTime() == STREAM_STATUS_READY)
        m_pStreamingChannel->Stop();

    m_trackID = TrackID;
    m_nextTrackID = NextTrackID;
    m_startOffsetMs = StartOffsetMs;
    m_trackFlags = TrackFlags;
    m_bUserTrack = bUserTrack;
    m_bUserNextTrack = bUserNextTrack;

    m_bNeedService = true;

    LeaveCriticalSection(&m_mutex);
}

// unlike Android's, it decodes Ogg Vorbis or a user track, only holds the mutex while it services, and doesn't test
// IsSmallStream
void CAEStreamThread::Service()
{
    unsigned int TrackID, StartOffsetMs;
    int NextTrackID;
    char TrackFlags;
    bool bUserTrack, bUserNextTrack;
    CAEStreamingDecoder *nextTrack = NULL, *track;

    m_pStreamingChannel->UpdatePlayTime();

    if (m_bShouldStop)
    {
        m_bShouldStop = false;
#ifdef __SWITCH__
        m_bInvalidTrack = false;
#endif
        m_pStreamingChannel->Stop();
    }

    if (!m_bNeedService)
    {
        if (!m_bInvalidTrack)
        {
            m_playingTrackID = m_pStreamingChannel->GetPlayingTrackID();
            m_playTime = m_pStreamingChannel->GetPlayTime();
            m_activeTrackID = m_pStreamingChannel->GetActiveTrackID();
            m_trackLengthMs = m_pStreamingChannel->GetLength();
        }
        return;
    }

    EnterCriticalSection(&m_mutex);

    TrackID = m_trackID;
    NextTrackID = m_nextTrackID;
    bUserTrack = m_bUserTrack;
    bUserNextTrack = m_bUserNextTrack;
    TrackFlags = m_trackFlags;
    StartOffsetMs = m_startOffsetMs;

    bool bSamePlayingTrack = (NextTrackID != -1 && m_pStreamingChannel->GetPlayingTrackID() == TrackID);

    m_bNeedService = false;

    LeaveCriticalSection(&m_mutex);

    // Buka file SD Card & inisialisasi/seek Ogg Vorbis di luar m_mutex agar main thread tidak freeze
    if (NextTrackID != -1)
    {
        if (bUserNextTrack)
            nextTrack = userTracksStuff.CreateDecoder(NextTrackID);
        else
            nextTrack = new CAEVorbisDecoder(m_pTrackLoader->GetDataStream(NextTrackID), false);

        if (nextTrack && !nextTrack->Initialise())
        {
            delete nextTrack;
            nextTrack = NULL;
        }
    }

    track = NULL;
    if (!bSamePlayingTrack)
    {
        if (bUserTrack)
            track = userTracksStuff.CreateDecoder(TrackID);
        else
            track = new CAEVorbisDecoder(m_pTrackLoader->GetDataStream(TrackID), false);

        if (track && track->Initialise())
        {
            // sa_modern #5676: some PC radio entries contain only a Vorbis header.
            // Start an empty track at its end and let the next one play normally.
            const long lengthMs = track->GetStreamLengthMs();
            track->SetCursor(lengthMs > 0 ? StartOffsetMs % lengthMs : 0);
        }
        else
        {
            delete track;
            track = NULL;
        }
    }

    EnterCriticalSection(&m_mutex);

    if (m_bNeedService)
    {
        delete track;
        delete nextTrack;
        LeaveCriticalSection(&m_mutex);
        return;
    }

    if (NextTrackID == -1)
        m_pStreamingChannel->SetNextStream(NULL);

    if (NextTrackID != -1 && m_pStreamingChannel->GetPlayingTrackID() == TrackID)
    {
        delete track;
        if (nextTrack)
            m_pStreamingChannel->SetNextStream(nextTrack);

        m_pStreamingChannel->SetReady();
    }
    else
    {
        if (track)
        {
            if (nextTrack)
                m_pStreamingChannel->SetNextStream(nextTrack);
            else
                m_pStreamingChannel->SetNextStream(NULL);

            m_pStreamingChannel->PrepareStream(track, TrackFlags, true);
            m_bInvalidTrack = false;
        }
        else
        {
            m_pStreamingChannel->SetNextStream(NULL);

            if (nextTrack)
            {
                m_pStreamingChannel->PrepareStream(nextTrack, TrackFlags, true);
                m_bInvalidTrack = false;
            }
            else
                m_bInvalidTrack = true;
        }
    }

    if (!m_bInvalidTrack)
    {
        m_playingTrackID = m_pStreamingChannel->GetPlayingTrackID();
        m_playTime = m_pStreamingChannel->GetPlayTime();
        m_activeTrackID = m_pStreamingChannel->GetActiveTrackID();
        m_trackLengthMs = m_pStreamingChannel->GetLength();
    }
    else
    {
        if (NextTrackID == -1)
        {
            m_playingTrackID = TrackID;
            m_activeTrackID = TrackID;
        }
        else
        {
            m_playingTrackID = NextTrackID;
            m_activeTrackID = NextTrackID;
        }
    }

    LeaveCriticalSection(&m_mutex);
}

// unlike Android's, it doesn't test for the streaming channel
long int CAEStreamThread::GetTrackPlayTime()
{
    if (!m_bInvalidTrack)
        return m_pStreamingChannel->GetPlayTime();
    return STREAM_STATUS_NO_TRACK;
}

int CAEStreamThread::GetTrackLengthMs()
{
    return m_trackLengthMs;
}

int CAEStreamThread::GetActiveTrackID()
{
    return m_activeTrackID;
}

int CAEStreamThread::GetPlayingTrackID()
{
    return m_playingTrackID;
}

void CAEStreamThread::StopTrack()
{
    m_bShouldStop = true;
}
