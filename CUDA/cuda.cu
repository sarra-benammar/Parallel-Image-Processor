#include <stdio.h>
#include <stdlib.h>
#include <time.h>

#define N 20

// Kernel sur GPU
__global__ void addVectors(int *a, int *b, int *c, int *d, int *result, int n) {
    int i = threadIdx.x + blockIdx.x * blockDim.x;
    if (i < n) {
        result[i] = a[i] + b[i] + c[i] + d[i];
    }
}

int main() {
    int h_a[N], h_b[N], h_c[N], h_d[N], h_result[N];
    int *d_a, *d_b, *d_c, *d_d, *d_result;
    int size = N * sizeof(int);
    
    srand(time(NULL));
    
    // Remplir vecteurs avec valeurs aléatoires 0-1000
    printf("Vecteurs :\n");
    for(int i = 0; i < N; i++) {
        h_a[i] = rand() % 1001;
        h_b[i] = rand() % 1001;
        h_c[i] = rand() % 1001;
        h_d[i] = rand() % 1001;
        printf("a[%d]=%d b[%d]=%d c[%d]=%d d[%d]=%d\n", 
               i, h_a[i], i, h_b[i], i, h_c[i], i, h_d[i]);
    }
    
    // Allocation mémoire GPU
    cudaMalloc(&d_a, size);
    cudaMalloc(&d_b, size);
    cudaMalloc(&d_c, size);
    cudaMalloc(&d_d, size);
    cudaMalloc(&d_result, size);
    
    // Copie CPU → GPU
    cudaMemcpy(d_a, h_a, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_b, h_b, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_c, h_c, size, cudaMemcpyHostToDevice);
    cudaMemcpy(d_d, h_d, size, cudaMemcpyHostToDevice);
    
    // Lancement kernel (1 bloc, N threads)
    addVectors<<<1, N>>>(d_a, d_b, d_c, d_d, d_result, N);
    
    cudaDeviceSynchronize();
    
    // Copie résultat GPU → CPU
    cudaMemcpy(h_result, d_result, size, cudaMemcpyDeviceToHost);
    
    // Affichage résultat
    printf("\nRésultat (somme des 4 vecteurs) :\n");
    for(int i = 0; i < N; i++) {
        printf("result[%d] = %d\n", i, h_result[i]);
    }
    
    // Libération mémoire
    cudaFree(d_a); cudaFree(d_b); cudaFree(d_c);
    cudaFree(d_d); cudaFree(d_result);
    
    return 0;
}