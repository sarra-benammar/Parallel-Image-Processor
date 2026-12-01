// main.cu
#include <stdio.h>
#include <stdlib.h>
#include <cuda_runtime.h>
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION
#define STBI_NO_SIMD
#include "stb_image.h"
#include "stb_image_write.h"

// Noyaux CUDA
__global__ void filtreNoirBlancGPU(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    
    if (x < largeur && y < hauteur) {
        int idx = (y * largeur + x) * canaux;
        unsigned char gris = (unsigned char)(0.299f * entree[idx] + 
                                             0.587f * entree[idx+1] + 
                                             0.114f * entree[idx+2]);
        sortie[y * largeur + x] = gris;
    }
}

__global__ void filtreRadiologieGPU(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    
    if (x < largeur && y < hauteur) {
        int idx = (y * largeur + x) * canaux;
        unsigned char gris = (unsigned char)(0.299f * entree[idx] + 
                                             0.587f * entree[idx+1] + 
                                             0.114f * entree[idx+2]);
        int inverse = 255 - gris;
        int rehausse = (int)((inverse - 128) * 1.3f + 128);
        if (rehausse < 0) rehausse = 0;
        if (rehausse > 255) rehausse = 255;
        sortie[y * largeur + x] = (unsigned char)rehausse;
    }
}

__global__ void filtreSurveillanceGPU(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    int x = blockIdx.x * blockDim.x + threadIdx.x;
    int y = blockIdx.y * blockDim.y + threadIdx.y;
    
    if (x < largeur && y < hauteur) {
        int idx = (y * largeur + x) * canaux;
        unsigned char gris = (unsigned char)(0.299f * entree[idx] + 
                                             0.587f * entree[idx+1] + 
                                             0.114f * entree[idx+2]);
        
        int bruit = (x * 1103515245 + y * 12345) & 0x3F;
        int val = gris + (bruit - 32);
        if (val < 0) val = 0;
        if (val > 255) val = 255;
        
        int idxSortie = (y * largeur + x) * 3;
        float ligneScan = (y % 3 == 0) ? 0.6f : 1.0f;
        
        sortie[idxSortie] = (unsigned char)(val * 0.2f * ligneScan);
        sortie[idxSortie + 1] = (unsigned char)(val * ligneScan);
        sortie[idxSortie + 2] = (unsigned char)(val * 0.3f * ligneScan);
    }
}

// Fonctions CPU de secours
void filtreNoirBlancCPU(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    for (int y = 0; y < hauteur; y++) {
        for (int x = 0; x < largeur; x++) {
            int idx = (y * largeur + x) * canaux;
            unsigned char gris = (unsigned char)(0.299f * entree[idx] + 
                                                 0.587f * entree[idx+1] + 
                                                 0.114f * entree[idx+2]);
            sortie[y * largeur + x] = gris;
        }
    }
}

void filtreRadiologieCPU(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    for (int y = 0; y < hauteur; y++) {
        for (int x = 0; x < largeur; x++) {
            int idx = (y * largeur + x) * canaux;
            unsigned char gris = (unsigned char)(0.299f * entree[idx] + 
                                                 0.587f * entree[idx+1] + 
                                                 0.114f * entree[idx+2]);
            int inverse = 255 - gris;
            int rehausse = (int)((inverse - 128) * 1.3f + 128);
            if (rehausse < 0) rehausse = 0;
            if (rehausse > 255) rehausse = 255;
            sortie[y * largeur + x] = (unsigned char)rehausse;
        }
    }
}

void filtreSurveillanceCPU(unsigned char *entree, unsigned char *sortie, int largeur, int hauteur, int canaux) {
    for (int y = 0; y < hauteur; y++) {
        for (int x = 0; x < largeur; x++) {
            int idx = (y * largeur + x) * canaux;
            unsigned char gris = (unsigned char)(0.299f * entree[idx] + 
                                                 0.587f * entree[idx+1] + 
                                                 0.114f * entree[idx+2]);
            
            int bruit = (x * 1103515245 + y * 12345) & 0x3F;
            int val = gris + (bruit - 32);
            if (val < 0) val = 0;
            if (val > 255) val = 255;
            
            int idxSortie = (y * largeur + x) * 3;
            float ligneScan = (y % 3 == 0) ? 0.6f : 1.0f;
            
            sortie[idxSortie] = (unsigned char)(val * 0.2f * ligneScan);
            sortie[idxSortie + 1] = (unsigned char)(val * ligneScan);
            sortie[idxSortie + 2] = (unsigned char)(val * 0.3f * ligneScan);
        }
    }
}

// Fonctions d'histogramme
void calculerHistogramme(unsigned char *donnees, int taille, int *histogramme, int classes) {
    memset(histogramme, 0, classes * sizeof(int));
    for (int i = 0; i < taille; i++) {
        int classe = (donnees[i] * classes) / 256;
        if (classe >= classes) classe = classes - 1;
        histogramme[classe]++;
    }
}

void creerHistogrammeCouleur(int *histogramme, int classes, int largeur, int hauteur, const char *fichier) {
    unsigned char *image = (unsigned char*)calloc(largeur * hauteur * 3, 1);
    
    int maxFreq = 0;
    for (int i = 0; i < classes; i++) {
        if (histogramme[i] > maxFreq) maxFreq = histogramme[i];
    }
    if (maxFreq == 0) maxFreq = 1;
    
    int largeurBarre = largeur / classes;
    if (largeurBarre < 1) largeurBarre = 1;
    
    for (int i = 0; i < classes && i * largeurBarre < largeur; i++) {
        int hauteurBarre = (int)((float)histogramme[i] / maxFreq * (hauteur - 60));
        if (hauteurBarre > hauteur - 60) hauteurBarre = hauteur - 60;
        
        float ratio = (float)i / classes;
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
    
    for (int x = 0; x < largeur; x++) {
        int idx = ((hauteur - 1) * largeur + x) * 3;
        image[idx] = 255;
        image[idx+1] = 255;
        image[idx+2] = 255;
    }
    
    stbi_write_jpg(fichier, largeur, hauteur, 3, image, 95);
    free(image);
}

void verifierDonneesImage(unsigned char *donnees, int taille, const char *nom) {
    int min = 255, max = 0;
    long somme = 0;
    for (int i = 0; i < taille; i++) {
        if (donnees[i] < min) min = donnees[i];
        if (donnees[i] > max) max = donnees[i];
        somme += donnees[i];
    }
    printf("    %s: min=%d, max=%d, moyenne=%.2f\n", nom, min, max, (float)somme/taille);
}

int main() {
    printf("\n");
    printf("========================================\n");
    printf("  TRAITEMENT D'IMAGES AVEC CUDA\n");
    printf("  Trois Filtres + Histogrammes Couleur\n");
    printf("========================================\n\n");
    
    // Verifier disponibilite CUDA
    int utiliserCUDA = 0;
    int nombreDispositifs = 0;
    cudaError_t erreur = cudaGetDeviceCount(&nombreDispositifs);
    
    if (erreur == cudaSuccess && nombreDispositifs > 0) {
        cudaDeviceProp proprietes;
        cudaGetDeviceProperties(&proprietes, 0);
        printf("GPU CUDA detecte: %s\n", proprietes.name);
        printf("Capacite de calcul: %d.%d\n", proprietes.major, proprietes.minor);
        printf("Nombre de multiprocesseurs: %d\n", proprietes.multiProcessorCount);
        printf("Memoire GPU: %.2f GB\n", proprietes.totalGlobalMem / (1024.0 * 1024.0 * 1024.0));
        utiliserCUDA = 1;
    } else {
        printf("CUDA non disponible: %s\n", cudaGetErrorString(erreur));
        printf("Utilisation du mode CPU de secours\n");
    }
    
    int largeur, hauteur, canaux;
    
    // Charger l'image
    printf("\n[1] Chargement de l'image...\n");
    unsigned char *h_entree = stbi_load("input.jpg", &largeur, &hauteur, &canaux, 0);
    
    if (!h_entree) {
        printf("    ERREUR: Impossible de charger input.jpg\n");
        printf("    Creation d'une image de test...\n");
        
        largeur = 512;
        hauteur = 512;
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
    int tailleImage = nombrePixels * canaux;
    
    // Allouer memoire hote
    unsigned char *h_noirblanc = (unsigned char*)malloc(nombrePixels);
    unsigned char *h_radio = (unsigned char*)malloc(nombrePixels);
    unsigned char *h_surv = (unsigned char*)malloc(nombrePixels * 3);
    
    if (!h_noirblanc || !h_radio || !h_surv) {
        printf("ERREUR: Allocation memoire hote echouee\n");
        return 1;
    }
    
    double tempsDebut = clock() / (double)CLOCKS_PER_SEC;
    cudaEvent_t debut, fin;
    
    printf("\n[2] Application des filtres...\n");
    
    if (utiliserCUDA) {
        printf("    Utilisation de l'acceleration GPU...\n");
        
        // Allouer memoire GPU
        unsigned char *d_entree, *d_noirblanc, *d_radio, *d_surv;
        
        cudaEventCreate(&debut);
        cudaEventCreate(&fin);
        
        cudaEventRecord(debut, 0);
        
        erreur = cudaMalloc(&d_entree, tailleImage);
        if (erreur != cudaSuccess) {
            printf("    Allocation GPU echouee: %s, passage au CPU\n", cudaGetErrorString(erreur));
            goto utiliser_cpu;
        }
        
        erreur = cudaMalloc(&d_noirblanc, nombrePixels);
        if (erreur != cudaSuccess) {
            printf("    Allocation GPU echouee: %s, passage au CPU\n", cudaGetErrorString(erreur));
            cudaFree(d_entree);
            goto utiliser_cpu;
        }
        
        erreur = cudaMalloc(&d_radio, nombrePixels);
        if (erreur != cudaSuccess) {
            printf("    Allocation GPU echouee: %s, passage au CPU\n", cudaGetErrorString(erreur));
            cudaFree(d_entree);
            cudaFree(d_noirblanc);
            goto utiliser_cpu;
        }
        
        erreur = cudaMalloc(&d_surv, nombrePixels * 3);
        if (erreur != cudaSuccess) {
            printf("    Allocation GPU echouee: %s, passage au CPU\n", cudaGetErrorString(erreur));
            cudaFree(d_entree);
            cudaFree(d_noirblanc);
            cudaFree(d_radio);
            goto utiliser_cpu;
        }
        
        // Copie vers GPU
        cudaMemcpy(d_entree, h_entree, tailleImage, cudaMemcpyHostToDevice);
        
        // Configuration des noyaux
        dim3 tailleBloc(16, 16);
        dim3 tailleGrille((largeur + 15) / 16, (hauteur + 15) / 16);
        
        // Execution des noyaux
        printf("    Execution filtre Noir et Blanc sur GPU...\n");
        cudaEventRecord(debut, 0);
        filtreNoirBlancGPU<<<tailleGrille, tailleBloc>>>(d_entree, d_noirblanc, largeur, hauteur, canaux);
        cudaEventRecord(fin, 0);
        cudaEventSynchronize(fin);
        float tempsNoirBlanc;
        cudaEventElapsedTime(&tempsNoirBlanc, debut, fin);
        
        printf("    Execution filtre Radiologie sur GPU...\n");
        cudaEventRecord(debut, 0);
        filtreRadiologieGPU<<<tailleGrille, tailleBloc>>>(d_entree, d_radio, largeur, hauteur, canaux);
        cudaEventRecord(fin, 0);
        cudaEventSynchronize(fin);
        float tempsRadio;
        cudaEventElapsedTime(&tempsRadio, debut, fin);
        
        printf("    Execution filtre Surveillance sur GPU...\n");
        cudaEventRecord(debut, 0);
        filtreSurveillanceGPU<<<tailleGrille, tailleBloc>>>(d_entree, d_surv, largeur, hauteur, canaux);
        cudaEventRecord(fin, 0);
        cudaEventSynchronize(fin);
        float tempsSurv;
        cudaEventElapsedTime(&tempsSurv, debut, fin);
        
        // Verifier erreurs
        erreur = cudaGetLastError();
        if (erreur != cudaSuccess) {
            printf("    Erreur noyau GPU: %s, passage au CPU\n", cudaGetErrorString(erreur));
            cudaFree(d_entree);
            cudaFree(d_noirblanc);
            cudaFree(d_radio);
            cudaFree(d_surv);
            goto utiliser_cpu;
        }
        
        // Copie des resultats
        cudaMemcpy(h_noirblanc, d_noirblanc, nombrePixels, cudaMemcpyDeviceToHost);
        cudaMemcpy(h_radio, d_radio, nombrePixels, cudaMemcpyDeviceToHost);
        cudaMemcpy(h_surv, d_surv, nombrePixels * 3, cudaMemcpyDeviceToHost);
        
        printf("\n    Temps d'execution GPU:\n");
        printf("      Filtre Noir et Blanc: %.3f ms\n", tempsNoirBlanc);
        printf("      Filtre Radiologie: %.3f ms\n", tempsRadio);
        printf("      Filtre Surveillance: %.3f ms\n", tempsSurv);
        
        // Nettoyage
        cudaFree(d_entree);
        cudaFree(d_noirblanc);
        cudaFree(d_radio);
        cudaFree(d_surv);
        cudaEventDestroy(debut);
        cudaEventDestroy(fin);
        
    } else {
        utiliser_cpu:
        printf("    Utilisation du CPU pour le traitement...\n");
        
        clock_t debutCPU = clock();
        printf("    Execution filtre Noir et Blanc sur CPU...\n");
        filtreNoirBlancCPU(h_entree, h_noirblanc, largeur, hauteur, canaux);
        clock_t finCPU = clock();
        double tempsNoirBlancCPU = (double)(finCPU - debutCPU) / CLOCKS_PER_SEC * 1000;
        
        debutCPU = clock();
        printf("    Execution filtre Radiologie sur CPU...\n");
        filtreRadiologieCPU(h_entree, h_radio, largeur, hauteur, canaux);
        finCPU = clock();
        double tempsRadioCPU = (double)(finCPU - debutCPU) / CLOCKS_PER_SEC * 1000;
        
        debutCPU = clock();
        printf("    Execution filtre Surveillance sur CPU...\n");
        filtreSurveillanceCPU(h_entree, h_surv, largeur, hauteur, canaux);
        finCPU = clock();
        double tempsSurvCPU = (double)(finCPU - debutCPU) / CLOCKS_PER_SEC * 1000;
        
        printf("\n    Temps d'execution CPU:\n");
        printf("      Filtre Noir et Blanc: %.3f ms\n", tempsNoirBlancCPU);
        printf("      Filtre Radiologie: %.3f ms\n", tempsRadioCPU);
        printf("      Filtre Surveillance: %.3f ms\n", tempsSurvCPU);
    }
    
    // Verification des resultats
    printf("\n[3] Verification des resultats des filtres...\n");
    verifierDonneesImage(h_noirblanc, nombrePixels, "Noir et Blanc");
    verifierDonneesImage(h_radio, nombrePixels, "Radiologie");
    
    int min_surv = 255, max_surv = 0;
    long somme_surv = 0;
    for (int i = 0; i < nombrePixels; i++) {
        int val = h_surv[i * 3 + 1];
        if (val < min_surv) min_surv = val;
        if (val > max_surv) max_surv = val;
        somme_surv += val;
    }
    printf("    Surveillance: min=%d, max=%d, moyenne=%.2f\n", min_surv, max_surv, (float)somme_surv/nombrePixels);
    
    // Sauvegarde des images
    printf("\n[4] Sauvegarde des images de sortie...\n");
    
    int resultat = stbi_write_jpg("output_cuda_blackwhite.jpg", largeur, hauteur, 1, h_noirblanc, 95);
    printf("    output_cuda_blackwhite.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    resultat = stbi_write_jpg("output_cuda_radiology.jpg", largeur, hauteur, 1, h_radio, 95);
    printf("    output_cuda_radiology.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    resultat = stbi_write_jpg("output_cuda_surveillance.jpg", largeur, hauteur, 3, h_surv, 95);
    printf("    output_cuda_surveillance.jpg: %s\n", resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    // Generation des histogrammes
    printf("\n[5] Generation des histogrammes couleur...\n");
    
    int classes = 64;
    int *histogramme = (int*)malloc(classes * sizeof(int));
    int largeurHisto = 800;
    int hauteurHisto = 400;
    
    calculerHistogramme(h_noirblanc, nombrePixels, histogramme, classes);
    creerHistogrammeCouleur(histogramme, classes, largeurHisto, hauteurHisto, "histogram_cuda_blackwhite.jpg");
    printf("    histogram_cuda_blackwhite.jpg cree\n");
    
    calculerHistogramme(h_radio, nombrePixels, histogramme, classes);
    creerHistogrammeCouleur(histogramme, classes, largeurHisto, hauteurHisto, "histogram_cuda_radiology.jpg");
    printf("    histogram_cuda_radiology.jpg cree\n");
    
    unsigned char *h_surv_gris = (unsigned char*)malloc(nombrePixels);
    for (int i = 0; i < nombrePixels; i++) {
        h_surv_gris[i] = h_surv[i * 3 + 1];
    }
    calculerHistogramme(h_surv_gris, nombrePixels, histogramme, classes);
    creerHistogrammeCouleur(histogramme, classes, largeurHisto, hauteurHisto, "histogram_cuda_surveillance.jpg");
    printf("    histogram_cuda_surveillance.jpg cree\n");
    
    free(h_surv_gris);
    free(histogramme);
    
    double tempsFin = clock() / (double)CLOCKS_PER_SEC;
    double tempsTotal = tempsFin - tempsDebut;
    
    // Nettoyage
    free(h_noirblanc);
    free(h_radio);
    free(h_surv);
    stbi_image_free(h_entree);
    
    printf("\n========================================\n");
    printf("  TRAITEMENT CUDA TERMINE AVEC SUCCES\n");
    printf("========================================\n");
    printf("\nStatistiques d'execution:\n");
    printf("  Image: %d x %d pixels (%.2f MPixels)\n", largeur, hauteur, (float)nombrePixels/1000000);
    printf("  Temps total: %.3f secondes\n", tempsTotal);
    printf("  Debit: %.2f MPixels/seconde\n", (nombrePixels/1000000.0)/tempsTotal);
    printf("\nFichiers generes:\n");
    printf("  output_cuda_blackwhite.jpg - Conversion noir et blanc\n");
    printf("  output_cuda_radiology.jpg - Effet radiologique\n");
    printf("  output_cuda_surveillance.jpg - Effet camera surveillance\n");
    printf("  histogram_cuda_blackwhite.jpg - Histogramme couleur\n");
    printf("  histogram_cuda_radiology.jpg - Histogramme couleur\n");
    printf("  histogram_cuda_surveillance.jpg - Histogramme couleur\n\n");
    
    return 0;
}