// mpi_complete.c
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include "stb_image.h"
#include "stb_image_write.h"
#include <mpi.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>

// Filtre Noir et Blanc
void filtreNoirBlanc(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    int taille = largeur * hauteur;
    for (int i = 0; i < taille; i++) {
        int idx = i * canaux;
        sortie[i] = (unsigned char)(0.299f * entree[idx] + 
                                    0.587f * entree[idx+1] + 
                                    0.114f * entree[idx+2]);
    }
}

// Filtre Radiologie
void filtreRadiologie(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    int taille = largeur * hauteur;
    for (int i = 0; i < taille; i++) {
        int idx = i * canaux;
        unsigned char gris = (unsigned char)(0.299f * entree[idx] + 
                                             0.587f * entree[idx+1] + 
                                             0.114f * entree[idx+2]);
        int inverse = 255 - gris;
        int rehausse = (int)((inverse - 128) * 1.3f + 128);
        if (rehausse < 0) rehausse = 0;
        if (rehausse > 255) rehausse = 255;
        sortie[i] = (unsigned char)rehausse;
    }
}

// Filtre Surveillance
void filtreSurveillance(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    int taille = largeur * hauteur;
    for (int i = 0; i < taille; i++) {
        int idx = i * canaux;
        unsigned char gris = (unsigned char)(0.299f * entree[idx] + 
                                             0.587f * entree[idx+1] + 
                                             0.114f * entree[idx+2]);
        
        int x = i % largeur;
        int y = i / largeur;
        int bruit = (x * 1103515245 + y * 12345) & 0x3F;
        int val = gris + (bruit - 32);
        if (val < 0) val = 0;
        if (val > 255) val = 255;
        
        int idxSortie = i * 3;
        float ligneScan = (y % 3 == 0) ? 0.6f : 1.0f;
        
        sortie[idxSortie] = (unsigned char)(val * 0.2f * ligneScan);
        sortie[idxSortie + 1] = (unsigned char)(val * ligneScan);
        sortie[idxSortie + 2] = (unsigned char)(val * 0.3f * ligneScan);
    }
}

// Calcul histogramme
void calculerHistogramme(unsigned char *donnees, int taille, int *histogramme) {
    memset(histogramme, 0, 256 * sizeof(int));
    for (int i = 0; i < taille; i++) {
        histogramme[donnees[i]]++;
    }
}

// Creation histogramme couleur
void creerHistogrammeCouleur(int *histogramme, int largeur, int hauteur, const char *fichier) {
    unsigned char *image = (unsigned char*)calloc(largeur * hauteur * 3, 1);
    
    int maxFreq = 0;
    for (int i = 0; i < 256; i++) {
        if (histogramme[i] > maxFreq) maxFreq = histogramme[i];
    }
    if (maxFreq == 0) maxFreq = 1;
    
    int largeurBarre = largeur / 256;
    if (largeurBarre < 1) largeurBarre = 1;
    
    for (int i = 0; i < 256 && i * largeurBarre < largeur; i++) {
        int hauteurBarre = (int)((float)histogramme[i] / maxFreq * (hauteur - 60));
        if (hauteurBarre > hauteur - 60) hauteurBarre = hauteur - 60;
        
        float ratio = (float)i / 255;
        int r = (int)(ratio * 255);
        int g = (int)((1 - fabs(ratio - 0.5) * 2) * 255);
        int b = (int)((1 - ratio) * 255);
        
        for (int w = 0; w < largeurBarre && (i * largeurBarre + w) < largeur; w++) {
            for (int h = 0; h < hauteurBarre; h++) {
                int idx = ((hauteur - 1 - h) * largeur + (i * largeurBarre + w)) * 3;
                image[idx] = r;
                image[idx+1] = g;
                image[idx+2] = b;
            }
        }
    }
    
    stbi_write_jpg(fichier, largeur, hauteur, 3, image, 95);
    free(image);
}

int main(int argc, char** argv) {
    MPI_Init(&argc, &argv);
    
    int rang, taille_comm;
    MPI_Comm_rank(MPI_COMM_WORLD, &rang);
    MPI_Comm_size(MPI_COMM_WORLD, &taille_comm);
    
    double tempsDebut = MPI_Wtime();
    
    int largeur, hauteur, canaux;
    unsigned char *h_entree = NULL;
    
    if (rang == 0) {
        printf("\n");
        printf("========================================\n");
        printf("  TRAITEMENT D'IMAGES AVEC MPI\n");
        printf("  Trois Filtres + Histogrammes Couleur\n");
        printf("========================================\n\n");
        
        printf("[1] Chargement de l'image...\n");
        h_entree = stbi_load("input.jpg", &largeur, &hauteur, &canaux, 0);
        
        if (!h_entree) {
            printf("    ERREUR: Impossible de charger input.jpg\n");
            printf("    Creation d'une image de test...\n");
            
            largeur = 800;
            hauteur = 600;
            canaux = 3;
            h_entree = (unsigned char*)malloc(largeur * hauteur * canaux);
            
            for (int y = 0; y < hauteur; y++) {
                for (int x = 0; x < largeur; x++) {
                    int idx = (y * largeur + x) * canaux;
                    h_entree[idx] = (unsigned char)((x + y) % 256);
                    h_entree[idx+1] = (unsigned char)((x * 2) % 256);
                    h_entree[idx+2] = (unsigned char)((y * 2) % 256);
                }
            }
            printf("    Image de test creee: %d x %d pixels\n", largeur, hauteur);
        } else {
            printf("    Succes! Image: %d x %d pixels, %d canaux\n", largeur, hauteur, canaux);
            printf("    Premier pixel RGB: (%d, %d, %d)\n", h_entree[0], h_entree[1], h_entree[2]);
        }
    }
    
    // Diffusion des dimensions
    MPI_Bcast(&largeur, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&hauteur, 1, MPI_INT, 0, MPI_COMM_WORLD);
    MPI_Bcast(&canaux, 1, MPI_INT, 0, MPI_COMM_WORLD);
    
    int nombrePixels = largeur * hauteur;
    int tailleImage = nombrePixels * canaux;
    
    // Distribution du travail
    int lignesParProcessus = hauteur / taille_comm;
    int ligneDebut = rang * lignesParProcessus;
    int ligneFin = (rang == taille_comm - 1) ? hauteur : (rang + 1) * lignesParProcessus;
    int hauteurLocale = ligneFin - ligneDebut;
    int pixelsLocaux = hauteurLocale * largeur;
    
    // Allocation memoire locale
    unsigned char *entreeLocal = (unsigned char*)malloc(pixelsLocaux * canaux);
    unsigned char *noirblancLocal = (unsigned char*)malloc(pixelsLocaux);
    unsigned char *radioLocal = (unsigned char*)malloc(pixelsLocaux);
    unsigned char *survLocal = (unsigned char*)malloc(pixelsLocaux * 3);
    
    if (rang == 0) {
        // Distribution des donnees
        memcpy(entreeLocal, h_entree + (ligneDebut * largeur * canaux), pixelsLocaux * canaux);
        
        for (int i = 1; i < taille_comm; i++) {
            int procDebut = i * lignesParProcessus;
            int procHauteur = (i == taille_comm - 1) ? hauteur - procDebut : lignesParProcessus;
            int procPixels = procHauteur * largeur;
            
            MPI_Send(h_entree + (procDebut * largeur * canaux), 
                     procPixels * canaux, MPI_UNSIGNED_CHAR,
                     i, 0, MPI_COMM_WORLD);
        }
        
        printf("\n[2] Configuration MPI:\n");
        printf("    Processus MPI: %d\n", taille_comm);
        printf("    Distribution: %d lignes par processus\n", lignesParProcessus);
    } else {
        MPI_Recv(entreeLocal, pixelsLocaux * canaux, MPI_UNSIGNED_CHAR,
                 0, 0, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
    }
    
    if (rang == 0) {
        printf("    Processus 0: traite lignes %d-%d\n", ligneDebut, ligneFin-1);
    } else {
        printf("    Processus %d: traite lignes %d-%d\n", rang, ligneDebut, ligneFin-1);
    }
    
    // Application des filtres en parallele
    double tempsFiltreDebut = MPI_Wtime();
    
    filtreNoirBlanc(entreeLocal, noirblancLocal, largeur, hauteurLocale, canaux);
    filtreRadiologie(entreeLocal, radioLocal, largeur, hauteurLocale, canaux);
    filtreSurveillance(entreeLocal, survLocal, largeur, hauteurLocale, canaux);
    
    double tempsFiltreFin = MPI_Wtime();
    double tempsFiltreLocal = tempsFiltreFin - tempsFiltreDebut;
    
    // Rassemblement des resultats
    unsigned char *globalNoirBlanc = NULL;
    unsigned char *globalRadio = NULL;
    unsigned char *globalSurv = NULL;
    
    if (rang == 0) {
        globalNoirBlanc = (unsigned char*)malloc(nombrePixels);
        globalRadio = (unsigned char*)malloc(nombrePixels);
        globalSurv = (unsigned char*)malloc(nombrePixels * 3);
        
        // Copie des donnees du processus 0
        memcpy(globalNoirBlanc + (ligneDebut * largeur), noirblancLocal, pixelsLocaux);
        memcpy(globalRadio + (ligneDebut * largeur), radioLocal, pixelsLocaux);
        memcpy(globalSurv + (ligneDebut * largeur * 3), survLocal, pixelsLocaux * 3);
        
        // Reception des autres processus
        for (int i = 1; i < taille_comm; i++) {
            int procDebut = i * lignesParProcessus;
            int procHauteur = (i == taille_comm - 1) ? hauteur - procDebut : lignesParProcessus;
            int procPixels = procHauteur * largeur;
            
            MPI_Recv(globalNoirBlanc + (procDebut * largeur), procPixels, MPI_UNSIGNED_CHAR,
                     i, 1, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Recv(globalRadio + (procDebut * largeur), procPixels, MPI_UNSIGNED_CHAR,
                     i, 2, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
            MPI_Recv(globalSurv + (procDebut * largeur * 3), procPixels * 3, MPI_UNSIGNED_CHAR,
                     i, 3, MPI_COMM_WORLD, MPI_STATUS_IGNORE);
        }
        
        double tempsRassemblement = MPI_Wtime() - tempsFiltreFin;
        
        printf("\n[3] Temps d'execution MPI:\n");
        printf("    Traitement parallele: %.3f secondes\n", tempsFiltreLocal);
        printf("    Rassemblement des donnees: %.3f secondes\n", tempsRassemblement);
        
        // Verification des resultats
        printf("\n[4] Verification des resultats des filtres...\n");
        
        int min_bw = 255, max_bw = 0;
        long long somme_bw = 0;
        for (int i = 0; i < nombrePixels; i++) {
            if (globalNoirBlanc[i] < min_bw) min_bw = globalNoirBlanc[i];
            if (globalNoirBlanc[i] > max_bw) max_bw = globalNoirBlanc[i];
            somme_bw += globalNoirBlanc[i];
        }
        printf("    Noir et Blanc: min=%d, max=%d, moyenne=%.2f\n", min_bw, max_bw, (float)somme_bw/nombrePixels);
        
        int min_radio = 255, max_radio = 0;
        long long somme_radio = 0;
        for (int i = 0; i < nombrePixels; i++) {
            if (globalRadio[i] < min_radio) min_radio = globalRadio[i];
            if (globalRadio[i] > max_radio) max_radio = globalRadio[i];
            somme_radio += globalRadio[i];
        }
        printf("    Radiologie: min=%d, max=%d, moyenne=%.2f\n", min_radio, max_radio, (float)somme_radio/nombrePixels);
        
        // Sauvegarde des images
        printf("\n[5] Sauvegarde des images de sortie...\n");
        
        int resultat = stbi_write_jpg("output_mpi_blackwhite.jpg", largeur, hauteur, 1, globalNoirBlanc, 95);
        printf("    output_mpi_blackwhite.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
        
        resultat = stbi_write_jpg("output_mpi_radiology.jpg", largeur, hauteur, 1, globalRadio, 95);
        printf("    output_mpi_radiology.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
        
        resultat = stbi_write_jpg("output_mpi_surveillance.jpg", largeur, hauteur, 3, globalSurv, 95);
        printf("    output_mpi_surveillance.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
        
        // Generation des histogrammes
        printf("\n[6] Generation des histogrammes couleur...\n");
        
        int hist[256];
        int largeurHisto = 800;
        int hauteurHisto = 400;
        
        calculerHistogramme(globalNoirBlanc, nombrePixels, hist);
        creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, "histogram_mpi_blackwhite.jpg");
        printf("    histogram_mpi_blackwhite.jpg cree\n");
        
        calculerHistogramme(globalRadio, nombrePixels, hist);
        creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, "histogram_mpi_radiology.jpg");
        printf("    histogram_mpi_radiology.jpg cree\n");
        
        unsigned char *survGris = (unsigned char*)malloc(nombrePixels);
        for (int i = 0; i < nombrePixels; i++) {
            survGris[i] = globalSurv[i * 3 + 1];
        }
        calculerHistogramme(survGris, nombrePixels, hist);
        creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, "histogram_mpi_surveillance.jpg");
        printf("    histogram_mpi_surveillance.jpg cree\n");
        
        free(survGris);
        
        double tempsTotal = MPI_Wtime() - tempsDebut;
        
        printf("\n========================================\n");
        printf("  TRAITEMENT MPI TERMINE AVEC SUCCES\n");
        printf("========================================\n");
        printf("\nStatistiques d'execution:\n");
        printf("  Image: %d x %d pixels (%.2f MPixels)\n", largeur, hauteur, (float)nombrePixels/1000000);
        printf("  Processus MPI: %d\n", taille_comm);
        printf("  Temps total: %.3f secondes\n", tempsTotal);
        printf("  Debit: %.2f MPixels/seconde\n", (nombrePixels/1000000.0)/tempsTotal);
        printf("\nFichiers generes:\n");
        printf("  output_mpi_blackwhite.jpg - Conversion noir et blanc\n");
        printf("  output_mpi_radiology.jpg - Effet radiologique\n");
        printf("  output_mpi_surveillance.jpg - Effet camera surveillance\n");
        printf("  histogram_mpi_blackwhite.jpg - Histogramme couleur\n");
        printf("  histogram_mpi_radiology.jpg - Histogramme couleur\n");
        printf("  histogram_mpi_surveillance.jpg - Histogramme couleur\n\n");
        
        free(globalNoirBlanc);
        free(globalRadio);
        free(globalSurv);
        free(h_entree);
    } else {
        MPI_Send(noirblancLocal, pixelsLocaux, MPI_UNSIGNED_CHAR, 0, 1, MPI_COMM_WORLD);
        MPI_Send(radioLocal, pixelsLocaux, MPI_UNSIGNED_CHAR, 0, 2, MPI_COMM_WORLD);
        MPI_Send(survLocal, pixelsLocaux * 3, MPI_UNSIGNED_CHAR, 0, 3, MPI_COMM_WORLD);
    }
    
    free(entreeLocal);
    free(noirblancLocal);
    free(radioLocal);
    free(survLocal);
    
    MPI_Finalize();
    return 0;
}