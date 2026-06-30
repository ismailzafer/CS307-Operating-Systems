

#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/wait.h>

// Buffer for output
#define BUFFER 1024 

int curNode=0;

void execProcess( int *num1, int num2, int curDepth, int leftRight, int *res , const char *whichExecution);
void buildTree(int maxD , int curD , int leftRight , int *num2 , int *num1);
void printDashes(int curD);
void printDepth1(int curD, int leftRight);
void printDepth2(int curD, int leftRight, int saveNum1, int curNode);
void printResult(int res);

void printDashes(int curD) {
    for (int i = 0; i < curD; i++) {

        printf("---");
    }
}

void printDepth1(int curD, int leftRight) {
    printf("> current depth: %d, lr: %d\n", curD, leftRight);
}

void printDepth2(int curD, int leftRight, int saveNum1, int curNode) {
    printf("> current depth: %d, lr: %d, my num1: %d, my num2: %d\n", curD, leftRight, saveNum1, curNode);
}

void printResult(int res) {
    printf("> my result is: %d\n", res);
}

// A function to create binary tree
void buildTree(int maxD , int curD , int leftRight ,  int *num2 , int *num1 ) {

    if (curD > maxD) return ;

    printDashes(curD);
    printDepth1(curD,leftRight);

    // non-leaf node actions
    if ( curD == 0 ){
        printf("Please enter num1 for the root: ");
        scanf("%d", num1);}
    
    printDashes(curD);
    printf("> my num1 is: %d\n", *num1);

    // original values saved in order to keep them after recursive calls  

    int *saveNode;
    int res = 0;
    int saveNum2 = *num2;
    int saveNum1 = *num1;
    
    if (maxD > curD) {
        // to create left child
        buildTree(maxD , curD + 1 , 0 , num2 , num1);
 
        // updated values is used to pass the right child or to the parent
        printDashes(curD);

        printDepth2(curD, leftRight, saveNum1, curNode);
        saveNode = &curNode ;

        if (leftRight == 0) {
            execProcess( &saveNum1, *saveNode, curD, leftRight, &res,"./left");
        } else {
            execProcess( &saveNum1, *saveNode, curD, leftRight, &res,"./right");
        }
        if ( &res!=num1 ){
            printDashes(curD);
            printResult(res); }

        num1=&res;

        //  creating right child
        buildTree(maxD, curD + 1, 1, num2, num1);  

    } else {
        // if leaf node do the necessary executions
        if (leftRight == 0) {
            execProcess( num1, *num2, curD, leftRight, &res, "./left");
        } 
        else {
            execProcess( num1, *num2, curD, leftRight, &res,"./right");
        }

        if (&res!=num1){
            printDashes(curD);
            printResult(res);}
        *num1 = res;
  
        curNode=res;
    }
    // change num 2 value
    *num2 = saveNum2; 
    //  new values of the current node value
    saveNum2=*num1;
}

// function to execute child processes
void execProcess( int *num1 , int num2 , int curDepth , int leftRight , int *res , const char *whichExecution) {
    // Create two pipes
    int ChildPipe1[2];
    pipe(ChildPipe1);
    int ChildPipe2[2];   
    pipe(ChildPipe2);

    int pid = fork();

    //parent
    if (pid > 0) { 
        // Close ChildPipe1 write end
        close(ChildPipe1[1]); 
        // Close ChildPipe2 read end
        close(ChildPipe2[0]); 
        
        // Write to child
        FILE *stream = fdopen( ChildPipe2[1] , "w");

        fprintf(stream, "%d %d\n", *num1 , num2 );
        fclose(stream);

        // Read from child
        char newBuffer[BUFFER];
        read(ChildPipe1[0] , newBuffer , BUFFER );

        // Wait child
        wait(NULL); 

        // Convert res to int then use it
        sscanf(newBuffer, "%d", res);
        num2 = *num1;
        *num1 = *res; 

    }
    // child
    else if (pid == 0) { 
        
        // close read of ChildPipe1
        close(ChildPipe1[0]); 
        // close write of ChildPipe2
        close(ChildPipe2[1]); 
        
        // make STDOUT change to write of ChildPipe1
        dup2(ChildPipe1[1], STDOUT_FILENO);
        
        // make STDIN change to  read of ChildPipe2
        dup2(ChildPipe2[0], STDIN_FILENO); 
        
        char execP[1024];
        snprintf(execP, sizeof(execP), "%s", whichExecution);

        char *arguments[] = {execP, NULL};
        execvp(execP, arguments);

        // fail condition of exec
        perror("execvp");
        exit(1);

    } 
    else {

        perror("fork");
        exit(1);

    }
}


int main(int argc, char *argv[]) {

    if (argc != 4) {

        fprintf(stderr, "Usage: %s <curDepth> <maxDepth> <left-right>\n", argv[0] );
        return 1;

    }

    int num1=0; int num2=1;
    int leftRight = atoi(argv[3]);
    int maxD = atoi(argv[2]);
    int curD = atoi(argv[1]);
    
    
    buildTree(maxD , curD , leftRight , &num2 , &num1);

    printf("The final result is: %d\n",curNode );

    return 0;

}