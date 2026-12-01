#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include "stb_image.h"
#include "stb_image_write.h"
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
    double tempsDebut = clock();
    
    int largeur, hauteur, canaux;
    unsigned char *imageEntree = NULL;
    char cheminImage[512] = {0};
    
    // Chemin de sortie - CHANGE THIS TO YOUR PATH
    char output_path[512] = "C:\\Users\\sarra\\OneDrive\\Desktop\\Projet\\Sequential\\";
    
    printf("\n");
    printf("========================================\n");
    printf("  TRAITEMENT D'IMAGES SEQUENTIEL\n");
    printf("  Trois Filtres + Histogrammes Couleur\n");
    printf("========================================\n\n");
    
    printf("Les images seront sauvegardees dans:\n");
    printf("  %s\n\n", output_path);
    
    // Demander le chemin de l'image
    printf("Entrez le chemin de l'image (ou glissez-deposez le fichier ici):\n");
    printf("> ");
    fgets(cheminImage, sizeof(cheminImage), stdin);
    cheminImage[strcspn(cheminImage, "\n")] = 0;
    
    // Enlever les guillemets si presents
    if (cheminImage[0] == '"') {
        memmove(cheminImage, cheminImage + 1, strlen(cheminImage));
        cheminImage[strlen(cheminImage) - 1] = 0;
    }
    
    // Chargement de l'image
    printf("\n[1] Chargement de l'image: %s\n", cheminImage);
    
    if (strlen(cheminImage) > 0) {
        imageEntree = stbi_load(cheminImage, &largeur, &hauteur, &canaux, 0);
    }
    
    if (!imageEntree) {
        printf("    ERREUR: Impossible de charger l'image!\n");
        printf("    Creation d'une image de test...\n");
        
        largeur = 800;
        hauteur = 600;
        canaux = 3;
        imageEntree = (unsigned char*)malloc(largeur * hauteur * canaux);
        
        for (int y = 0; y < hauteur; y++) {
            for (int x = 0; x < largeur; x++) {
                int idx = (y * largeur + x) * canaux;
                imageEntree[idx] = (unsigned char)((x + y) % 256);
                imageEntree[idx+1] = (unsigned char)((x * 2) % 256);
                imageEntree[idx+2] = (unsigned char)((y * 2) % 256);
            }
        }
        printf("    Image de test creee: %d x %d pixels\n", largeur, hauteur);
    } else {
        printf("    Succes! Image: %d x %d pixels, %d canaux\n", largeur, hauteur, canaux);
        printf("    Premier pixel RGB: (%d, %d, %d)\n", imageEntree[0], imageEntree[1], imageEntree[2]);
    }
    
    int nombrePixels = largeur * hauteur;
    
    // Allocation des images de sortie
    unsigned char *imageNoirBlanc = (unsigned char*)malloc(nombrePixels);
    unsigned char *imageRadiologie = (unsigned char*)malloc(nombrePixels);
    unsigned char *imageSurveillance = (unsigned char*)malloc(nombrePixels * 3);
    
    printf("\n[2] Application des filtres...\n");
    
    // Application des filtres
    double tempsFiltreDebut = clock();
    
    printf("    Application du filtre Noir et Blanc...\n");
    filtreNoirBlanc(imageEntree, imageNoirBlanc, largeur, hauteur, canaux);
    
    printf("    Application du filtre Radiologie...\n");
    filtreRadiologie(imageEntree, imageRadiologie, largeur, hauteur, canaux);
    
    printf("    Application du filtre Surveillance...\n");
    filtreSurveillance(imageEntree, imageSurveillance, largeur, hauteur, canaux);
    
    double tempsFiltreFin = clock();
    double tempsFiltre = (tempsFiltreFin - tempsFiltreDebut) / CLOCKS_PER_SEC;
    
    printf("\n[3] Temps d'execution:\n");
    printf("    Application des filtres: %.3f secondes\n", tempsFiltre);
    
    // Verification des resultats
    printf("\n[4] Verification des resultats des filtres...\n");
    
    int min_bw = 255, max_bw = 0;
    long long somme_bw = 0;
    for (int i = 0; i < nombrePixels; i++) {
        if (imageNoirBlanc[i] < min_bw) min_bw = imageNoirBlanc[i];
        if (imageNoirBlanc[i] > max_bw) max_bw = imageNoirBlanc[i];
        somme_bw += imageNoirBlanc[i];
    }
    printf("    Noir et Blanc: min=%d, max=%d, moyenne=%.2f\n", min_bw, max_bw, (float)somme_bw/nombrePixels);
    
    int min_radio = 255, max_radio = 0;
    long long somme_radio = 0;
    for (int i = 0; i < nombrePixels; i++) {
        if (imageRadiologie[i] < min_radio) min_radio = imageRadiologie[i];
        if (imageRadiologie[i] > max_radio) max_radio = imageRadiologie[i];
        somme_radio += imageRadiologie[i];
    }
    printf("    Radiologie: min=%d, max=%d, moyenne=%.2f\n", min_radio, max_radio, (float)somme_radio/nombrePixels);
    
    // Sauvegarde des images dans le dossier specifie
    printf("\n[5] Sauvegarde des images de sortie dans:\n");
    printf("    %s\n", output_path);
    
    char filepath[512];
    
    sprintf(filepath, "%soutput_sequential_blackwhite.jpg", output_path);
    int resultat = stbi_write_jpg(filepath, largeur, hauteur, 1, imageNoirBlanc, 95);
    printf("    %s: %s\n", filepath, resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    sprintf(filepath, "%soutput_sequential_radiology.jpg", output_path);
    resultat = stbi_write_jpg(filepath, largeur, hauteur, 1, imageRadiologie, 95);
    printf("    %s: %s\n", filepath, resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    sprintf(filepath, "%soutput_sequential_surveillance.jpg", output_path);
    resultat = stbi_write_jpg(filepath, largeur, hauteur, 3, imageSurveillance, 95);
    printf("    %s: %s\n", filepath, resultat ? "SAUVEGARDE REUSSIE" : "ECHEC");
    
    // Generation des histogrammes
    printf("\n[6] Generation des histogrammes couleur...\n");
    
    int hist[256];
    int largeurHisto = 800;
    int hauteurHisto = 400;
    
    sprintf(filepath, "%shistogram_sequential_blackwhite.jpg", output_path);
    calculerHistogramme(imageNoirBlanc, nombrePixels, hist);
    creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, filepath);
    printf("    %s cree\n", filepath);
    
    sprintf(filepath, "%shistogram_sequential_radiology.jpg", output_path);
    calculerHistogramme(imageRadiologie, nombrePixels, hist);
    creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, filepath);
    printf("    %s cree\n", filepath);
    
    unsigned char *survGris = (unsigned char*)malloc(nombrePixels);
    for (int i = 0; i < nombrePixels; i++) {
        survGris[i] = imageSurveillance[i * 3 + 1];
    }
    sprintf(filepath, "%shistogram_sequential_surveillance.jpg", output_path);
    calculerHistogramme(survGris, nombrePixels, hist);
    creerHistogrammeCouleur(hist, largeurHisto, hauteurHisto, filepath);
    printf("    %s cree\n", filepath);
    
    free(survGris);
    
    double tempsTotal = (clock() - tempsDebut) / CLOCKS_PER_SEC;
    
    printf("\n========================================\n");
    printf("  TRAITEMENT SEQUENTIEL TERMINE AVEC SUCCES\n");
    printf("========================================\n");
    printf("\nStatistiques d'execution:\n");
    printf("  Image: %d x %d pixels (%.2f MPixels)\n", largeur, hauteur, (float)nombrePixels/1000000);
    printf("  Temps total: %.3f secondes\n", tempsTotal);
    printf("  Debit: %.2f MPixels/seconde\n", (nombrePixels/1000000.0)/tempsTotal);
    printf("\nFichiers generes dans:\n");
    printf("  %s\n", output_path);
    printf("    - output_sequential_blackwhite.jpg\n");
    printf("    - output_sequential_radiology.jpg\n");
    printf("    - output_sequential_surveillance.jpg\n");
    printf("    - histogram_sequential_blackwhite.jpg\n");
    printf("    - histogram_sequential_radiology.jpg\n");
    printf("    - histogram_sequential_surveillance.jpg\n\n");
    
    // Liberation de la memoire
    free(imageEntree);
    free(imageNoirBlanc);
    free(imageRadiologie);
    free(imageSurveillance);
    
    printf("Appuyez sur Entree pour quitter...");
    getchar();
    
    return 0;
}