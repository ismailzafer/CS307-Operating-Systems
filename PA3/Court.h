//Ismail Zafer Ozdemir
//28946

#ifndef COURT_H
#define COURT_H

#include <iostream>
#include <semaphore.h>
#include <stdexcept>
#include <cstdio>
#include <pthread.h>



using namespace std;

class Court {
public:

    Court (int player_amount, int referee_exist) ;

    ~Court ();

    void enter();
    void play();
    void leave();

private:

    bool matchPlaying;
    pthread_t referee_pthread;
    int player_amount;
    int referee_exist;
    int player_num_curr;

    //used to control access to the court
    sem_t court_sem;
    //used to track start of match
    sem_t match_sem_start;
    //used to track end of match
    sem_t match_sem_end;
    //used to track referee leaves the match first
    sem_t referee_leave_sem;
    // used to ensure thread-safe access to shared variables
    pthread_mutex_t court_mtx;
};

Court::Court(int player_amount, int referee_exist):
        //initialize the player_amount with given number
        player_amount(player_amount), 
        //to track referee exist or not
        referee_exist(referee_exist), 
        //to track current players
        player_num_curr(0), 
        //to track is match playing or not
        matchPlaying(false) 
    {
    
    //if player amount is less then or equal to zero or referee is not equal to 0 or 1 
    //throw exception
    if (player_amount <= 0 || (referee_exist != 0 && referee_exist != 1)) {
        throw invalid_argument("An error occured.");
    }

    //initiliaze court_mtx
    pthread_mutex_init(&court_mtx, NULL);
    //initilize semaphores
    sem_init (&court_sem, 0, 1 ) ;
    sem_init (&match_sem_start,0, 0);
    
    sem_init (&match_sem_end, 0,0);  
    sem_init (&referee_leave_sem, 0, 0 );
   
}

Court::~Court(){
    //to destroy courts_sem semaphore
    sem_destroy (&court_sem);
    //to destroy match_sem_start semaphore 
    sem_destroy (&match_sem_start);
    //to destroy match_sem_end semaphore
    sem_destroy (&match_sem_end);
    //to destroy referee_leave_sem semaphore
    sem_destroy (&referee_leave_sem);
    //to destroy court_mtx semaphore
    pthread_mutex_destroy (&court_mtx);

}

void Court::enter(){

    printf("Thread ID: %lu, I have arrived at the court.\n", pthread_self() );
    //used for synchronization between threads
    sem_wait(&court_sem);
    //used to provide mutually exclusive access to shared resources
    pthread_mutex_lock(&court_mtx);
    //condition check for if match is playing or current number of players
    // is equal to required number of players plus referee
    
    if(matchPlaying || player_num_curr >= player_amount + referee_exist ){
        // if either condiiton is true thread unlocks the mutex 
        pthread_mutex_unlock(&court_mtx);
        //THRead unlocks the mutex
        sem_post   (&court_sem) ;
        //waits on semaphore to end
        sem_wait   (&match_sem_end) ;
        //waits match_sem_end
        sem_wait   (&court_sem);
        pthread_mutex_lock(&court_mtx);

    }
    //increment current num of players
    player_num_curr++;
    //if current player num equal to required num plus referee
    if(player_num_curr == player_amount + referee_exist) {
        //matchPlaying set to true
        matchPlaying = true;

        printf("Thread ID: %lu, There are enough players, starting a match.\n", pthread_self() );
        
        for(int i = 0; i < player_amount + referee_exist; ++i) {
            //all threads are signaled to start match
            sem_post(&match_sem_start);
        }
        //if referee exist
        if(referee_exist) {
            //referee id stored to use later on for first leave of referee
            referee_pthread = pthread_self();
        }
    }else{
        printf("Thread ID: %lu, There are only %d players, passing some time.\n", pthread_self() , player_num_curr );
    }
    //mutex unlock and semaphore post is used after completings its tasks
    //thread releases the mtx lock and posts to court_sem
    pthread_mutex_unlock (&court_mtx);
    sem_post (&court_sem);
    // if match is being played
    if (matchPlaying) {
        //this ensures that all players and refeeress are ready before the match begins
        sem_wait (&match_sem_start) ;
    }
}

void Court::leave() {
    //used for synchronization between threads
    sem_wait(&court_sem);
    // lock court_mtx to ensure thread-safe access
    pthread_mutex_lock(&court_mtx);
    //if match is being played
    if (matchPlaying) {
        //if match is playing and referee exist
        // and if thread is referee
        if (referee_exist && pthread_equal(pthread_self(), referee_pthread)) {
            //make referee leave
            printf("Thread ID: %lu, I am the referee and now, match is over. I am leaving.\n", pthread_self());
            for (int i = 0; i < player_amount; ++i) {
                sem_post(&referee_leave_sem);
            }
        } 
        //if match is playing and current thread is not referee
        // so it is a player
        else if (referee_exist) {
            //signals are sent to release the court_sem and wait
            //for the referee to leave before continuing
            sem_post(&court_sem);
            pthread_mutex_unlock(&court_mtx);
            sem_wait(&referee_leave_sem);
            sem_wait(&court_sem);
            pthread_mutex_lock(&court_mtx);
            printf("Thread ID: %lu, I am a player and now, I am leaving.\n", pthread_self());
        } else {
            printf("Thread ID: %lu, I am a player and now, I am leaving.\n", pthread_self());
        }
        //decrement player count
        player_num_curr--;
        //if thread is the last player in the court
        if (player_num_curr == 0) {
            //set matchPlaying to false
            matchPlaying = false;
            //print relevant message
            printf("Thread ID: %lu, everybody left, letting any waiting people know.\n", pthread_self());
            for (int i = 0; i < player_amount + referee_exist; ++i) {
                //loop used to signal end of the match to all thread that migh
                //be waiting for it to end
                sem_post(&match_sem_end);
            }
        }
    } else {
        //if match is not being played player leave from court
        printf("Thread ID: %lu, I was not able to find a match and I have to leave.\n", pthread_self());
        //decrement player count
        player_num_curr--;
        if (player_num_curr == 0) {
            for (int i = 0; i < player_amount + referee_exist; ++i) {
                //loop used to signal end of the match to all thread that migh
                //be waiting for it to end
                sem_post(&match_sem_end);
            }
        }
    }
    //unlock court_mtx
    pthread_mutex_unlock(&court_mtx);
    //post court_sem to allow other threads to enter the court
    sem_post(&court_sem);
}

#endif
