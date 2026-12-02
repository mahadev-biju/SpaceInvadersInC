
#include <stdio.h>
#include <string.h>

// Score structure
struct Score
{
    char name[50];
    int points;
    int rank;
};

// Read scores from file
int readScore(struct Score s[])
{
    FILE *fp;
    int n = 0;

    fp = fopen("savefile.dat", "r");

    if(fp == NULL)
        return 0;

    while(n < 100 &&
          fscanf(fp, "%49s %d", s[n].name,
                 &s[n].points) == 2)
    {
        n++;
    }

    fclose(fp);
    return n;
}

// Update score after game ends
void updateScore(struct Score s[], int *n,
                 char name[], int points)
{
    int i;

    for(i = 0; i < *n; i++)
    {
        if(strcmp(s[i].name, name) == 0)
        {
            s[i].points += points;
            return;
        }
    }

    if(*n < 100)
    {
        strcpy(s[*n].name, name);
        s[*n].points = points;
        (*n)++;
    }
}

// Sort scores and calculate ranks
void calculateRank(struct Score s[], int n)
{
    int i, j;
    struct Score temp;

    for(i = 0; i < n - 1; i++)
    {
        for(j = 0; j < n - i - 1; j++)
        {
            if(s[j].points < s[j + 1].points)
            {
                temp = s[j];
                s[j] = s[j + 1];
                s[j + 1] = temp;
            }
        }
    }

    for(i = 0; i < n; i++)
        s[i].rank = i + 1;
}

// Write scores to file
void writeScore(struct Score s[], int n)
{
    FILE *fp;
    int i;

    fp = fopen("savefile.dat", "w");

    if(fp == NULL)
    {
        printf("Unable to save file!\n");
        return;
    }

    for(i = 0; i < n; i++)
    {
        fprintf(fp, "%s %d\n",
                s[i].name,
                s[i].points);
    }

    fclose(fp);
}

// Display leaderboard
void displayScore(struct Score s[], int n)
{
    int i;

    printf("\n========== LEADERBOARD ==========\n");
    printf("Name\t\tPoints\tRank\n");

    for(i = 0; i < n; i++)
    {
        printf("%-15s\t%d\t%d\n",
               s[i].name,
               s[i].points,
               s[i].rank);
    }
}

int main()
{
    struct Score s[100];
    int n;

    n = readScore(s);

    // Test score updates
    updateScore(s, &n, "Rahul", 100);
    updateScore(s, &n, "Arun", 200);

    calculateRank(s, n);

    writeScore(s, n);

    displayScore(s, n);

    return 0;
}
