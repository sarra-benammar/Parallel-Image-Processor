// openmp_complete.c
#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include "stb_image.h"
#include "stb_image_write.h"
#include <omp.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>

// Filtre Noir et Blanc
void filtreNoirBlanc(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    int taille = largeur * hauteur;
    #pragma omp parallel for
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
    #pragma omp parallel for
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
    #pragma omp parallel for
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
    
    #pragma omp parallel
    {
        int histLocal[256] = {0};
        #pragma omp for
        for (int i = 0; i < taille; i++) {
            histLocal[donnees[i]]++;
        }
        #pragma omp critical
        {
            for (int i = 0; i < 256; i++) {
                histogramme[i] += histLocal[i];
            }
        }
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

int main() {
    printf("\n");
    printf("========================================\n");
    printf("  TRAITEMENT D'IMAGES AVEC OPENMP\n");
    printf("  Trois Filtres + Histogrammes Couleur\n");
    printf("========================================\n\n");
    
    int largeur, hauteur, canaux;
    
    printf("[1] Chargement de l'image...\n");
    unsigned char *h_entree = stbi_load("input.jpg", &largeur, &hauteur, &canaux, 0);
    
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
    
    int nombrePixels = largeur * hauteur;
    
    printf("\n[2] Configuration OpenMP:\n");
    printf("    Nombre maximum de threads: %d\n", omp_get_max_threads());
    #pragma omp parallel
    {
        #pragma omp single
        printf("    Threads utilises: %d\n", omp_get_num_threads());
    }
    
    // Allocation memoire
    unsigned char *h_noirblanc = (unsigned char*)malloc(nombrePixels);
    unsigned char *h_radio = (unsigned char*)malloc(nombrePixels);
    unsigned char *h_surv = (unsigned char*)malloc(nombrePixels * 3);
    
    double tempsDebut = omp_get_wtime();
    
    printf("\n[3] Application des filtres...\n");
    
    double t1 = omp_get_wtime();
    filtreNoirBlanc(h_entree, h_noirblanc, largeur, hauteur, canaux);
    double t2 = omp_get_wtime();
    printf("    Filtre Noir et Blanc: %.3f secondes\n", t2 - t1);
    
    t1 = omp_get_wtime();
    filtreRadiologie(h_entree, h_radio, largeur, hauteur, canaux);
    t2 = omp_get_wtime();
    printf("    Filtre Radiologie: %.3f secondes\n", t2 - t1);
    
    t1 = omp_get_wtime();
    filtreSurveillance(h_entree, h_surv, largeur, hauteur, canaux);
    t2 = omp_get_wtime();
    printf("    Filtre Surveillance: %.3f secondes\n", t2 - t1);
    
    // Verification des resultats
    printf("\n[4] Verification des resultats des filtres...\n");
    
    int min_bw = 255, max_bw = 0;
    long long somme_bw = 0;
    for (int i = 0; i < nombrePixels; i++) {
        if (h_noirblanc[i] < min_bw) min_bw = h_noirblanc[i];
        if (h_noirblanc[i] > max_bw) max_bw = h_noirblanc[i];
        somme_bw += h_noirblanc[i];
    }
    printf("    Noir et Blanc: min=%d, max=%d, moyenne=%.2f\n", min_bw, max_bw, (float)somme_bw/nombrePixels);
    
    int min_radio = 255, max_radio = 0;
    long long somme_radio = 0;
    for (int i = 0; i < nombrePixels; i++) {
        if (h_radio[i] < min_radio) min_radio = h_radio[i];
        if (h_radio[i] > max_radio) max_radio = h_radio[i];
        somme_radio += h_radio[i];
    }
    printf("    Radiologie: min=%d, max=%d, moyenne=%.2f\n", min_radio, max_radio, (float)somme_radio/nombrePixels);
    
    // Sauvegarde des images
    printf("\n[5] Sauvegarde des images de sortie...\n");
    
    int resultat = stbi_write_jpg("output_openmp_blackwhite.jpg", largeur, hauteur, 1, h_noirblanc, 95);
    printf("    output_openmp_blackwhite.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    resultat = stbi_write_jpg("output_openmp_radiology.jpg", largeur, hauteur, 1, h_radio, 95);
    printf("    output_openmp_radiology.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    resultat = stbi_write_jpg("output_openmp_surveillance.jpg", largeur, hauteur, 3, h_surv, 95);
    printf("    output_openmp_surveillance.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    // Generation des histogrammes
    printf("\n[6] Generation des histogrammes couleur...\n");
    
    int hist[256];
    int largeurHisto = 800;
    int hauteurHisto = 400;
    
    t1 = omp_get_wtime();
    calculerHistogramme(h_noirblanc, nombrePixels, hist);
    t2 = omp_get_wtime();
    printf("    Histogramme Noir et Blanc: %.3f secondes\n", t2 - t1);
    creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, "histogram_openmp_blackwhite.jpg");
    printf("    histogram_openmp_blackwhite.jpg cree\n");
    
    calculerHistogramme(h_radio, nombrePixels, hist);
    creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, "histogram_openmp_radiology.jpg");
    printf("    histogram_openmp_radiology.jpg cree\n");
    
    unsigned char *survGris = (unsigned char*)malloc(nombrePixels);
    for (int i = 0; i < nombrePixels; i++) {
        survGris[i] = h_surv[i * 3 + 1];
    }
    calculerHistogramme(survGris, nombrePixels, hist);
    creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, "histogram_openmp_surveillance.jpg");
    printf("    histogram_openmp_surveillance.jpg cree\n");
    
    free(survGris);
    
    double tempsTotal = omp_get_wtime() - tempsDebut;
    
    // Nettoyage
    free(h_noirblanc);
    free(h_radio);
    free(h_surv);
    stbi_image_free(h_entree);
    
    printf("\n========================================\n");
    printf("  TRAITEMENT OPENMP TERMINE AVEC SUCCES\n");
    printf("========================================\n");
    printf("\nStatistiques d'execution:\n");
    printf("  Image: %d x %d pixels (%.2f MPixels)\n", largeur, hauteur, (float)nombrePixels/1000000);
    printf("  Threads OpenMP: %d\n", omp_get_max_threads());
    printf("  Temps total: %.3f secondes\n", tempsTotal);
    printf("  Debit: %.2f MPixels/seconde\n", (nombrePixels/1000000.0)/tempsTotal);
    printf("\nFichiers generes:\n");
    printf("  output_openmp_blackwhite.jpg - Conversion noir et blanc\n");
    printf("  output_openmp_radiology.jpg - Effet radiologique\n");
    printf("  output_openmp_surveillance.jpg - Effet camera surveillance\n");
    printf("  histogram_openmp_blackwhite.jpg - Histogramme couleur\n");
    printf("  histogram_openmp_radiology.jpg - Histogramme couleur\n");
    printf("  histogram_openmp_surveillance.jpg - Histogramme couleur\n\n");
    
    return 0;
}