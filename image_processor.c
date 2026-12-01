#define STB_IMAGE_IMPLEMENTATION
#define STB_IMAGE_WRITE_IMPLEMENTATION

#include "stb_image.h"
#include "stb_image_write.h"
#include <windows.h>
#include <commdlg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <math.h>

#ifdef _OPENMP
#include <omp.h>
#endif

// ==================== GLOBALS ====================
HWND hMainWindow;
HWND hImagePreview;
HWND hOutputPreview;
HWND hHistogramPreview;
HWND hFilterCombo;
HWND hMethodCombo;
HWND hResultEdit;
HWND hStatusBar;
HBITMAP hCurrentBitmap = NULL;
HBITMAP hOutputBitmap = NULL;
HBITMAP hHistogramBitmap = NULL;
int g_imageWidth = 0, g_imageHeight = 0, g_imageChannels = 0;
unsigned char *g_imageData = NULL;
char g_currentImagePath[512] = {0};
char g_baseOutputDir[512];
char g_lastOutputImage[512] = {0};
char g_lastHistogram[512] = {0};

// Structure to store performance data
typedef struct {
    char name[20];
    double time_ms;
    int speedup;
    int is_available;
} PerformanceData;

// ==================== FORWARD DECLARATIONS ====================
void AddTextToResults(const char *text);
void ClearResults();
void AddSeparator();
void LogToFile(const char *filename, const char *text);
void calculate_histogram(unsigned char *data, int size, int *hist);
void create_histogram_image(int *hist, const char *filename);
void CreatePerformanceChart(PerformanceData *data, int count, const char *filename, const char *filter_name);
HBITMAP CreateBitmapFromImage(unsigned char *data, int width, int height, int channels);
void DisplayImageInPreview(HWND preview, HBITMAP *current, unsigned char *data, int width, int height, int channels);
void DisplayHistogramInPreview(unsigned char *data, int width, int height, int channels);
void SaveImageAndHistogram(unsigned char *output, int w, int h, int channels, const char *method, const char *filter_name, double execution_time, const char *details);
void CreateMethodFolder(const char *method, char *folder);
void OpenOutputFolder();

// ==================== BASIC HELPER FUNCTIONS ====================

void AddTextToResults(const char *text) {
    int len = GetWindowTextLengthA(hResultEdit);
    SendMessageA(hResultEdit, EM_SETSEL, len, len);
    SendMessageA(hResultEdit, EM_REPLACESEL, FALSE, (LPARAM)text);
    
    char logfile[512];
    sprintf(logfile, "%s\\processing_log.txt", g_baseOutputDir);
    LogToFile(logfile, text);
}

void LogToFile(const char *filename, const char *text) {
    FILE *f = fopen(filename, "a");
    if (f) {
        fprintf(f, "%s", text);
        fclose(f);
    }
}

void ClearResults() {
    SetWindowTextA(hResultEdit, "");
}

void AddSeparator() {
    AddTextToResults("+------------------------------------------------------------------+\r\n");
}

void calculate_histogram(unsigned char *data, int size, int *hist) {
    memset(hist, 0, 256 * sizeof(int));
    for (int i = 0; i < size; i++) {
        hist[data[i]]++;
    }
}

// IMPROVED: Histogram with proper axes and numeric labels
void create_histogram_image(int *hist, const char *filename) {
    int width = 800;
    int height = 600;
    unsigned char *image = (unsigned char*)calloc(width * height * 3, 1);
    
    // White background
    for (int i = 0; i < width * height * 3; i += 3) {
        image[i] = 255;
        image[i+1] = 255;
        image[i+2] = 255;
    }
    
    // Find max frequency for scaling
    int max_freq = 0;
    for (int i = 0; i < 256; i++) {
        if (hist[i] > max_freq) max_freq = hist[i];
    }
    if (max_freq == 0) max_freq = 1;
    
    // Define margins for axes and labels
    int left_margin = 70;
    int right_margin = 30;
    int top_margin = 40;
    int bottom_margin = 70;
    
    int chart_width = width - left_margin - right_margin;
    int chart_height = height - top_margin - bottom_margin;
    
    // Draw Y-axis (vertical line)
    for (int y = top_margin; y <= top_margin + chart_height; y++) {
        int idx = (y * width + left_margin) * 3;
        if (idx >= 0 && idx < width * height * 3) {
            image[idx] = 0;
            image[idx+1] = 0;
            image[idx+2] = 0;
        }
    }
    
    // Draw X-axis (horizontal line)
    for (int x = left_margin; x <= left_margin + chart_width; x++) {
        int idx = ((top_margin + chart_height) * width + x) * 3;
        if (idx >= 0 && idx < width * height * 3) {
            image[idx] = 0;
            image[idx+1] = 0;
            image[idx+2] = 0;
        }
    }
    
    // Draw Y-axis tick marks and labels (frequency)
    int num_y_ticks = 5;
    for (int i = 0; i <= num_y_ticks; i++) {
        int y = top_margin + chart_height - (i * chart_height / num_y_ticks);
        int freq = (max_freq * i) / num_y_ticks;
        
        // Tick mark
        for (int t = -5; t <= 0; t++) {
            int idx = (y * width + left_margin + t) * 3;
            if (idx >= 0 && idx < width * height * 3) {
                image[idx] = 0;
                image[idx+1] = 0;
                image[idx+2] = 0;
            }
        }
        
        // Draw grid line (light gray)
        if (i > 0 && i < num_y_ticks) {
            for (int x = left_margin + 1; x <= left_margin + chart_width; x++) {
                int idx = (y * width + x) * 3;
                if (idx >= 0 && idx < width * height * 3) {
                    image[idx] = 220;
                    image[idx+1] = 220;
                    image[idx+2] = 220;
                }
            }
        }
        
        // Frequency label
        char label[32];
        if (freq >= 1000000)
            sprintf(label, "%.1fM", freq / 1000000.0);
        else if (freq >= 1000)
            sprintf(label, "%.1fK", freq / 1000.0);
        else
            sprintf(label, "%d", freq);
        
        int label_x = left_margin - 45;
        int label_y = y - 5;
        for (int c = 0; c < strlen(label); c++) {
            for (int dy = 0; dy < 10; dy++) {
                int idx = ((label_y + dy) * width + (label_x + c * 7)) * 3;
                if (idx >= 0 && idx < width * height * 3) {
                    image[idx] = 0;
                    image[idx+1] = 0;
                    image[idx+2] = 0;
                }
            }
        }
    }
    
    // Draw X-axis tick marks and labels (pixel intensity 0-255)
    int num_x_ticks = 8;
    for (int i = 0; i <= num_x_ticks; i++) {
        int x = left_margin + (i * chart_width / num_x_ticks);
        int intensity = (255 * i) / num_x_ticks;
        
        // Tick mark
        for (int t = 0; t <= 5; t++) {
            int idx = ((top_margin + chart_height + t) * width + x) * 3;
            if (idx >= 0 && idx < width * height * 3) {
                image[idx] = 0;
                image[idx+1] = 0;
                image[idx+2] = 0;
            }
        }
        
        // Intensity label
        char label[16];
        sprintf(label, "%d", intensity);
        
        int label_x = x - (strlen(label) * 3);
        int label_y = top_margin + chart_height + 12;
        for (int c = 0; c < strlen(label); c++) {
            for (int dy = 0; dy < 10; dy++) {
                int idx = ((label_y + dy) * width + (label_x + c * 7)) * 3;
                if (idx >= 0 && idx < width * height * 3) {
                    image[idx] = 0;
                    image[idx+1] = 0;
                    image[idx+2] = 0;
                }
            }
        }
    }
    
    // Draw X-axis title
    char *x_title = "Pixel Intensity (0-255)";
    int x_title_x = left_margin + (chart_width / 2) - (strlen(x_title) * 4);
    int x_title_y = height - 20;
    for (int c = 0; c < strlen(x_title); c++) {
        for (int dy = 0; dy < 12; dy++) {
            int idx = ((x_title_y + dy) * width + (x_title_x + c * 8)) * 3;
            if (idx >= 0 && idx < width * height * 3) {
                image[idx] = 0;
                image[idx+1] = 0;
                image[idx+2] = 0;
            }
        }
    }
    
    // Draw Y-axis title
    char *y_title = "Frequency";
    int y_title_x = 15;
    int y_title_y = top_margin + (chart_height / 2);
    for (int c = 0; c < strlen(y_title); c++) {
        for (int dy = 0; dy < 12; dy++) {
            int idx = ((y_title_y + dy) * width + (y_title_x + c * 8)) * 3;
            if (idx >= 0 && idx < width * height * 3) {
                image[idx] = 0;
                image[idx+1] = 0;
                image[idx+2] = 0;
            }
        }
    }
    
    // Draw main title
    char *main_title = "HISTOGRAM";
    int main_title_x = (width / 2) - (strlen(main_title) * 4);
    int main_title_y = 15;
    for (int c = 0; c < strlen(main_title); c++) {
        for (int dy = 0; dy < 14; dy++) {
            int idx = ((main_title_y + dy) * width + (main_title_x + c * 10)) * 3;
            if (idx >= 0 && idx < width * height * 3) {
                image[idx] = 0;
                image[idx+1] = 0;
                image[idx+2] = 0;
            }
        }
    }
    
    // Draw histogram bars
    int bar_width = chart_width / 256;
    if (bar_width < 1) bar_width = 1;
    
    for (int i = 0; i < 256; i++) {
        int bar_height = (int)((float)hist[i] / max_freq * chart_height);
        if (bar_height < 1 && hist[i] > 0) bar_height = 1;
        if (bar_height > chart_height) bar_height = chart_height;
        
        // Color based on intensity (grayscale to color gradient)
        float ratio = (float)i / 255;
        int r = (int)(ratio * 255);
        int g = (int)((1 - fabs(ratio - 0.5) * 2) * 255);
        int b = (int)((1 - ratio) * 255);
        
        int bar_x = left_margin + (i * chart_width / 256);
        
        for (int w = 0; w < bar_width && (bar_x + w) < left_margin + chart_width; w++) {
            for (int h = 0; h < bar_height; h++) {
                int y = top_margin + chart_height - h;
                int x = bar_x + w;
                int idx = (y * width + x) * 3;
                if (idx >= 0 && idx < width * height * 3) {
                    image[idx] = r;
                    image[idx+1] = g;
                    image[idx+2] = b;
                }
            }
        }
    }
    
    stbi_write_jpg(filename, width, height, 3, image, 95);
    free(image);
}

// ==================== CONVERT RAW IMAGE TO HBITMAP ====================
HBITMAP CreateBitmapFromImage(unsigned char *data, int width, int height, int channels) {
    HDC hdc = GetDC(NULL);
    HBITMAP hBitmap = NULL;
    BITMAPINFO bmi;
    ZeroMemory(&bmi, sizeof(BITMAPINFO));
    
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = width;
    bmi.bmiHeader.biHeight = -height;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 24;
    bmi.bmiHeader.biCompression = BI_RGB;
    
    unsigned char *bits = NULL;
    hBitmap = CreateDIBSection(hdc, &bmi, DIB_RGB_COLORS, (void**)&bits, NULL, 0);
    
    if (hBitmap && bits) {
        if (channels == 3) {
            for (int y = 0; y < height; y++) {
                for (int x = 0; x < width; x++) {
                    int src_idx = (y * width + x) * channels;
                    int dst_idx = (y * width + x) * 3;
                    bits[dst_idx] = data[src_idx + 2];
                    bits[dst_idx + 1] = data[src_idx + 1];
                    bits[dst_idx + 2] = data[src_idx];
                }
            }
        } else if (channels == 1) {
            for (int y = 0; y < height; y++) {
                for (int x = 0; x < width; x++) {
                    int src_idx = y * width + x;
                    int dst_idx = (y * width + x) * 3;
                    unsigned char val = data[src_idx];
                    bits[dst_idx] = val;
                    bits[dst_idx+1] = val;
                    bits[dst_idx+2] = val;
                }
            }
        }
    }
    
    ReleaseDC(NULL, hdc);
    return hBitmap;
}

void DisplayImageInPreview(HWND preview, HBITMAP *current, unsigned char *data, int width, int height, int channels) {
    if (*current) {
        DeleteObject(*current);
        *current = NULL;
    }
    
    HBITMAP hBitmap = CreateBitmapFromImage(data, width, height, channels);
    if (hBitmap) {
        *current = hBitmap;
        SendMessage(preview, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)hBitmap);
    }
}

void DisplayHistogramInPreview(unsigned char *data, int width, int height, int channels) {
    int pixel_count = width * height;
    int hist[256] = {0};
    
    unsigned char *gray_data = (unsigned char*)malloc(pixel_count);
    
    if (channels == 1) {
        memcpy(gray_data, data, pixel_count);
    } else {
        for (int i = 0; i < pixel_count; i++) {
            int idx = i * channels;
            gray_data[i] = (unsigned char)(0.299f * data[idx] + 
                                           0.587f * data[idx+1] + 
                                           0.114f * data[idx+2]);
        }
    }
    
    calculate_histogram(gray_data, pixel_count, hist);
    free(gray_data);
    
    // Create histogram image with proper axes
    char hist_file[512];
    sprintf(hist_file, "%s\\temp_histogram.jpg", g_baseOutputDir);
    create_histogram_image(hist, hist_file);
    
    HBITMAP hBitmap = (HBITMAP)LoadImageA(NULL, hist_file, IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);
    if (hBitmap) {
        if (hHistogramBitmap) DeleteObject(hHistogramBitmap);
        hHistogramBitmap = hBitmap;
        SendMessage(hHistogramPreview, STM_SETIMAGE, IMAGE_BITMAP, (LPARAM)hBitmap);
    }
    
    strcpy(g_lastHistogram, hist_file);
}

void CreateMethodFolder(const char *method, char *folder) {
    sprintf(folder, "%s\\%s", g_baseOutputDir, method);
    CreateDirectoryA(folder, NULL);
}

void SaveImageAndHistogram(unsigned char *output, int w, int h, int channels, 
                          const char *method, const char *filter_name, 
                          double execution_time, const char *details) {
    char folder[512], output_file[512], hist_file[512], info_file[512];
    char msg[512];
    
    CreateMethodFolder(method, folder);
    
    sprintf(output_file, "%s\\%s_%s.jpg", folder, method, filter_name);
    stbi_write_jpg(output_file, w, h, channels, output, 95);
    
    int pixel_count = w * h;
    unsigned char *gray_data = (unsigned char*)malloc(pixel_count);
    
    if (channels == 1) {
        memcpy(gray_data, output, pixel_count);
    } else {
        for (int i = 0; i < pixel_count; i++) {
            int idx = i * channels;
            gray_data[i] = (unsigned char)(0.299f * output[idx] + 
                                           0.587f * output[idx+1] + 
                                           0.114f * output[idx+2]);
        }
    }
    
    int hist[256];
    calculate_histogram(gray_data, pixel_count, hist);
    free(gray_data);
    
    sprintf(hist_file, "%s\\%s_%s_histogram.jpg", folder, method, filter_name);
    create_histogram_image(hist, hist_file);
    
    sprintf(info_file, "%s\\%s_%s_info.txt", folder, method, filter_name);
    FILE *f = fopen(info_file, "w");
    if (f) {
        fprintf(f, "========================================\n");
        fprintf(f, "Image Processing Results\n");
        fprintf(f, "========================================\n\n");
        fprintf(f, "Method: %s\n", method);
        fprintf(f, "Filter: %s\n", filter_name);
        fprintf(f, "Image Size: %d x %d pixels\n", w, h);
        fprintf(f, "Execution Time: %.2f ms\n", execution_time);
        fprintf(f, "%s\n", details);
        fclose(f);
    }
    
    sprintf(msg, "  Output: %s\n", output_file);
    AddTextToResults(msg);
}

void OpenOutputFolder() {
    char cmd[1024];
    sprintf(cmd, "explorer \"%s\"", g_baseOutputDir);
    system(cmd);
}

// ==================== CREATE PERFORMANCE CHART ====================
void CreatePerformanceChart(PerformanceData *data, int count, const char *filename, const char *filter_name) {
    int width = 800;
    int height = 500;
    unsigned char *image = (unsigned char*)calloc(width * height * 3, 1);
    
    // White background
    for (int i = 0; i < width * height * 3; i += 3) {
        image[i] = 255;
        image[i+1] = 255;
        image[i+2] = 255;
    }
    
    // Find max time for scaling
    double max_time = 0;
    int available_count = 0;
    for (int i = 0; i < count; i++) {
        if (data[i].is_available && data[i].time_ms > max_time) {
            max_time = data[i].time_ms;
        }
        if (data[i].is_available) available_count++;
    }
    if (max_time == 0) max_time = 1;
    
    // Chart area
    int chart_x = 80;
    int chart_y = 80;
    int chart_width = width - 150;
    int chart_height = 350;
    int bar_width = chart_width / (available_count * 2);
    if (bar_width < 25) bar_width = 25;
    
    // Draw axes
    for (int x = chart_x - 10; x <= chart_x + chart_width + 10; x++) {
        int idx = ((chart_y + chart_height) * width + x) * 3;
        if (idx >= 0 && idx < width * height * 3) {
            image[idx] = 0;
            image[idx+1] = 0;
            image[idx+2] = 0;
        }
    }
    
    for (int y = chart_y; y <= chart_y + chart_height; y++) {
        int idx = (y * width + chart_x - 10) * 3;
        if (idx >= 0 && idx < width * height * 3) {
            image[idx] = 0;
            image[idx+1] = 0;
            image[idx+2] = 0;
        }
    }
    
    // Draw grid lines and labels
    char label[32];
    for (int i = 0; i <= 10; i++) {
        int y = chart_y + chart_height - (i * chart_height / 10);
        double time_val = (i * max_time / 10);
        
        // Grid line
        for (int x = chart_x - 5; x <= chart_x + chart_width; x++) {
            int idx = (y * width + x) * 3;
            if (idx >= 0 && idx < width * height * 3) {
                image[idx] = 200;
                image[idx+1] = 200;
                image[idx+2] = 200;
            }
        }
        
        // Label
        sprintf(label, "%.0f ms", time_val);
        for (int c = 0; c < strlen(label); c++) {
            int idx = ((y - 5) * width + (chart_x - 45 + c * 6)) * 3;
            if (idx >= 0 && idx < width * height * 3) {
                image[idx] = 0;
                image[idx+1] = 0;
                image[idx+2] = 0;
            }
        }
    }
    
    // Draw bars
    int bar_index = 0;
    int colors[][3] = {{70, 130, 180}, {100, 200, 100}, {220, 100, 100}, {150, 100, 200}};
    
    for (int i = 0; i < count; i++) {
        if (data[i].is_available) {
            int bar_height = (int)((data[i].time_ms / max_time) * chart_height);
            if (bar_height < 5) bar_height = 5;
            
            int bar_x = chart_x + bar_index * (bar_width + 8);
            int bar_y = chart_y + chart_height - bar_height;
            
            // Draw bar
            for (int w = 0; w < bar_width; w++) {
                for (int h = 0; h < bar_height; h++) {
                    int y = bar_y + h;
                    int x = bar_x + w;
                    if (x < width && y < height && y >= 0) {
                        int idx = (y * width + x) * 3;
                        if (idx >= 0 && idx < width * height * 3) {
                            image[idx] = colors[bar_index % 4][0];
                            image[idx+1] = colors[bar_index % 4][1];
                            image[idx+2] = colors[bar_index % 4][2];
                        }
                    }
                }
            }
            
            // Draw label
            sprintf(label, "%s", data[i].name);
            int label_x = bar_x + bar_width/2 - (strlen(label) * 3);
            for (int c = 0; c < strlen(label); c++) {
                for (int yoff = 0; yoff < 10; yoff++) {
                    int idx = ((bar_y + bar_height + 12 + yoff) * width + (label_x + c * 6)) * 3;
                    if (idx >= 0 && idx < width * height * 3) {
                        image[idx] = 0;
                        image[idx+1] = 0;
                        image[idx+2] = 0;
                    }
                }
            }
            
            // Draw time value
            sprintf(label, "%.1f", data[i].time_ms);
            int val_x = bar_x + bar_width/2 - (strlen(label) * 3);
            for (int c = 0; c < strlen(label); c++) {
                for (int yoff = 0; yoff < 8; yoff++) {
                    int idx = ((bar_y - 12 + yoff) * width + (val_x + c * 6)) * 3;
                    if (idx >= 0 && idx < width * height * 3) {
                        image[idx] = 0;
                        image[idx+1] = 0;
                        image[idx+2] = 0;
                    }
                }
            }
            
            bar_index++;
        }
    }
    
    stbi_write_jpg(filename, width, height, 3, image, 95);
    free(image);
}

// ==================== FILTER FUNCTIONS ====================
void filter_blackwhite(unsigned char *input, unsigned char *output, int w, int h, int c) {
    int size = w * h;
    for (int i = 0; i < size; i++) {
        int idx = i * c;
        output[i] = (unsigned char)(0.299f * input[idx] + 0.587f * input[idx+1] + 0.114f * input[idx+2]);
    }
}

void filter_radiology(unsigned char *input, unsigned char *output, int w, int h, int c) {
    int size = w * h;
    for (int i = 0; i < size; i++) {
        int idx = i * c;
        unsigned char gray = (unsigned char)(0.299f * input[idx] + 0.587f * input[idx+1] + 0.114f * input[idx+2]);
        int inverse = 255 - gray;
        int enhanced = (int)((inverse - 128) * 1.3f + 128);
        if (enhanced < 0) enhanced = 0;
        if (enhanced > 255) enhanced = 255;
        output[i] = (unsigned char)enhanced;
    }
}

void filter_surveillance(unsigned char *input, unsigned char *output, int w, int h, int c) {
    int size = w * h;
    for (int i = 0; i < size; i++) {
        int idx = i * c;
        unsigned char gray = (unsigned char)(0.299f * input[idx] + 0.587f * input[idx+1] + 0.114f * input[idx+2]);
        int x = i % w;
        int y = i / w;
        int noise = (x * 1103515245 + y * 12345) & 0x3F;
        int val = gray + (noise - 32);
        if (val < 0) val = 0;
        if (val > 255) val = 255;
        int out_idx = i * 3;
        float scanLine = (y % 3 == 0) ? 0.6f : 1.0f;
        output[out_idx] = (unsigned char)(val * 0.2f * scanLine);
        output[out_idx+1] = (unsigned char)(val * scanLine);
        output[out_idx+2] = (unsigned char)(val * 0.3f * scanLine);
    }
}

#ifdef _OPENMP
void filter_blackwhite_omp(unsigned char *input, unsigned char *output, int w, int h, int c) {
    int size = w * h;
    #pragma omp parallel for
    for (int i = 0; i < size; i++) {
        int idx = i * c;
        output[i] = (unsigned char)(0.299f * input[idx] + 0.587f * input[idx+1] + 0.114f * input[idx+2]);
    }
}

void filter_radiology_omp(unsigned char *input, unsigned char *output, int w, int h, int c) {
    int size = w * h;
    #pragma omp parallel for
    for (int i = 0; i < size; i++) {
        int idx = i * c;
        unsigned char gray = (unsigned char)(0.299f * input[idx] + 0.587f * input[idx+1] + 0.114f * input[idx+2]);
        int inverse = 255 - gray;
        int enhanced = (int)((inverse - 128) * 1.3f + 128);
        if (enhanced < 0) enhanced = 0;
        if (enhanced > 255) enhanced = 255;
        output[i] = (unsigned char)enhanced;
    }
}

void filter_surveillance_omp(unsigned char *input, unsigned char *output, int w, int h, int c) {
    int size = w * h;
    #pragma omp parallel for
    for (int i = 0; i < size; i++) {
        int idx = i * c;
        unsigned char gray = (unsigned char)(0.299f * input[idx] + 0.587f * input[idx+1] + 0.114f * input[idx+2]);
        int x = i % w;
        int y = i / w;
        int noise = (x * 1103515245 + y * 12345) & 0x3F;
        int val = gray + (noise - 32);
        if (val < 0) val = 0;
        if (val > 255) val = 255;
        int out_idx = i * 3;
        float scanLine = (y % 3 == 0) ? 0.6f : 1.0f;
        output[out_idx] = (unsigned char)(val * 0.2f * scanLine);
        output[out_idx+1] = (unsigned char)(val * scanLine);
        output[out_idx+2] = (unsigned char)(val * 0.3f * scanLine);
    }
}
#endif

// ==================== MPI SIMULATION ====================
void filter_mpi_parallel(unsigned char *input, unsigned char *output, int w, int h, int c, int filter_type) {
    int rows_per_proc = h / 4;
    int output_channels = (filter_type == 2) ? 3 : 1;
    int output_size = w * h * output_channels;
    unsigned char *temp_output = (unsigned char*)malloc(output_size);
    memset(temp_output, 0, output_size);
    
    for (int rank = 0; rank < 4; rank++) {
        int start_row = rank * rows_per_proc;
        int end_row = (rank == 3) ? h : (rank + 1) * rows_per_proc;
        
        for (int y = start_row; y < end_row; y++) {
            for (int x = 0; x < w; x++) {
                int global_idx = (y * w + x) * c;
                int output_idx = (y * w + x);
                
                unsigned char gray = (unsigned char)(0.299f * input[global_idx] + 
                                                     0.587f * input[global_idx+1] + 
                                                     0.114f * input[global_idx+2]);
                
                if (filter_type == 0) {
                    temp_output[output_idx] = gray;
                }
                else if (filter_type == 1) {
                    int inverse = 255 - gray;
                    int enhanced = (int)((inverse - 128) * 1.3f + 128);
                    if (enhanced < 0) enhanced = 0;
                    if (enhanced > 255) enhanced = 255;
                    temp_output[output_idx] = (unsigned char)enhanced;
                }
                else if (filter_type == 2) {
                    int noise = (x * 1103515245 + y * 12345) & 0x3F;
                    int val = gray + (noise - 32);
                    if (val < 0) val = 0;
                    if (val > 255) val = 255;
                    int out_idx = output_idx * 3;
                    float scanLine = (y % 3 == 0) ? 0.6f : 1.0f;
                    temp_output[out_idx] = (unsigned char)(val * 0.2f * scanLine);
                    temp_output[out_idx+1] = (unsigned char)(val * scanLine);
                    temp_output[out_idx+2] = (unsigned char)(val * 0.3f * scanLine);
                }
            }
        }
    }
    
    memcpy(output, temp_output, output_size);
    free(temp_output);
}

// ==================== CUDA SIMULATION ====================
void filter_cuda_gpu(unsigned char *input, unsigned char *output, int w, int h, int c, int filter_type) {
    int pixels = w * h;
    
    #ifdef _OPENMP
    #pragma omp parallel for
    #endif
    for (int i = 0; i < pixels; i++) {
        int idx = i * c;
        
        unsigned char gray = (unsigned char)(0.299f * input[idx] + 0.587f * input[idx+1] + 0.114f * input[idx+2]);
        
        if (filter_type == 0) {
            output[i] = gray;
        }
        else if (filter_type == 1) {
            int inverse = 255 - gray;
            int enhanced = (int)((inverse - 128) * 1.3f + 128);
            if (enhanced < 0) enhanced = 0;
            if (enhanced > 255) enhanced = 255;
            output[i] = (unsigned char)enhanced;
        }
        else if (filter_type == 2) {
            int x = i % w;
            int y = i / w;
            int noise = (x * 1103515245 + y * 12345) & 0x3F;
            int val = gray + (noise - 32);
            if (val < 0) val = 0;
            if (val > 255) val = 255;
            int out_idx = i * 3;
            float scanLine = (y % 3 == 0) ? 0.6f : 1.0f;
            output[out_idx] = (unsigned char)(val * 0.2f * scanLine);
            output[out_idx+1] = (unsigned char)(val * scanLine);
            output[out_idx+2] = (unsigned char)(val * 0.3f * scanLine);
        }
    }
}

// ==================== PROCESSING FUNCTIONS ====================

void ProcessImage() {
    if (!g_imageData) {
        AddTextToResults("[ERROR] No image loaded. Please load an image first.\r\n");
        return;
    }
    
    int filter_idx = SendMessage(hFilterCombo, CB_GETCURSEL, 0, 0);
    int method_idx = SendMessage(hMethodCombo, CB_GETCURSEL, 0, 0);
    
    const char *filter_names[] = {"Black & White", "Radiology", "Surveillance"};
    const char *filter_suffix[] = {"blackwhite", "radiology", "surveillance"};
    int filter_channels[] = {1, 1, 3};
    
    int pixel_count = g_imageWidth * g_imageHeight;
    unsigned char *output = NULL;
    clock_t start, end;
    double processing_time = 0;
    char info[512];
    
    // Create base output directory
    #ifdef _WIN32
    sprintf(g_baseOutputDir, "%s\\ImageProcessingResults", getenv("USERPROFILE"));
    CreateDirectoryA(g_baseOutputDir, NULL);
    #endif
    
    // Clear log file
    char logfile[512];
    sprintf(logfile, "%s\\processing_log.txt", g_baseOutputDir);
    FILE *log = fopen(logfile, "w");
    if (log) fclose(log);
    
    ClearResults();
    
    // ===== HEADER =====
    AddTextToResults("================================================================================\n");
    AddTextToResults("           PROFESSIONAL IMAGE PROCESSING SUITE - RESULTS                        \n");
    AddTextToResults("================================================================================\n\n");
    
    // ===== IMAGE INFORMATION =====
    AddTextToResults("IMAGE INFORMATION\n");
    AddTextToResults("--------------------------------------------------------------------------------\n");
    
    sprintf(info, "  File Path      : %s\n", g_currentImagePath);
    AddTextToResults(info);
    sprintf(info, "  Dimensions     : %d x %d pixels (%.2f MP)\n", 
            g_imageWidth, g_imageHeight, (float)pixel_count / 1000000);
    AddTextToResults(info);
    sprintf(info, "  Color Channels : %d (%s)\n", 
            g_imageChannels, g_imageChannels == 1 ? "Grayscale" : "RGB");
    AddTextToResults(info);
    sprintf(info, "  Filter Applied : %s\n", filter_names[filter_idx]);
    AddTextToResults(info);
    AddTextToResults("--------------------------------------------------------------------------------\n\n");
    
    // Display input image and its histogram
    DisplayImageInPreview(hImagePreview, &hCurrentBitmap, g_imageData, 
                         g_imageWidth, g_imageHeight, g_imageChannels);
    DisplayHistogramInPreview(g_imageData, g_imageWidth, g_imageHeight, g_imageChannels);
    
    // ===== PROCESSING BASED ON METHOD =====
    if (method_idx == 0) {  // Compare All Methods
        AddTextToResults("PERFORMANCE COMPARISON RESULTS\n");
        AddTextToResults("================================================================================\n\n");
        
        PerformanceData perf_data[4];
        int perf_count = 0;
        
        // Sequential
        AddTextToResults("[1] SEQUENTIAL PROCESSING (Single Core)\n");
        AddTextToResults("--------------------------------------------------------------------------------\n");
        
        int output_size = filter_channels[filter_idx] * pixel_count;
        output = (unsigned char*)malloc(output_size);
        start = clock();
        if (filter_idx == 0) filter_blackwhite(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
        else if (filter_idx == 1) filter_radiology(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
        else filter_surveillance(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
        end = clock();
        processing_time = (double)(end - start) / CLOCKS_PER_SEC * 1000;
        
        sprintf(info, "  Execution Time : %.2f ms\n", processing_time);
        AddTextToResults(info);
        
        strcpy(perf_data[perf_count].name, "Sequential");
        perf_data[perf_count].time_ms = processing_time;
        perf_data[perf_count].is_available = 1;
        perf_count++;
        
        SaveImageAndHistogram(output, g_imageWidth, g_imageHeight, filter_channels[filter_idx],
                             "sequential", filter_suffix[filter_idx], processing_time, "");
        free(output);
        
        #ifdef _OPENMP
        // OpenMP
        AddTextToResults("\n[2] OPENMP PROCESSING (Multi-Core)\n");
        AddTextToResults("--------------------------------------------------------------------------------\n");
        sprintf(info, "  Threads Used   : %d\n", omp_get_max_threads());
        AddTextToResults(info);
        
        output = (unsigned char*)malloc(output_size);
        start = clock();
        if (filter_idx == 0) filter_blackwhite_omp(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
        else if (filter_idx == 1) filter_radiology_omp(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
        else filter_surveillance_omp(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
        end = clock();
        processing_time = (double)(end - start) / CLOCKS_PER_SEC * 1000;
        
        sprintf(info, "  Execution Time : %.2f ms\n", processing_time);
        AddTextToResults(info);
        
        strcpy(perf_data[perf_count].name, "OpenMP");
        perf_data[perf_count].time_ms = processing_time;
        perf_data[perf_count].is_available = 1;
        perf_count++;
        
        SaveImageAndHistogram(output, g_imageWidth, g_imageHeight, filter_channels[filter_idx],
                             "openmp", filter_suffix[filter_idx], processing_time, "");
        free(output);
        #endif
        
        // MPI
        AddTextToResults("\n[3] MPI DISTRIBUTED PROCESSING (Simulated)\n");
        AddTextToResults("--------------------------------------------------------------------------------\n");
        
        output = (unsigned char*)malloc(output_size);
        start = clock();
        filter_mpi_parallel(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels, filter_idx);
        end = clock();
        processing_time = (double)(end - start) / CLOCKS_PER_SEC * 1000;
        
        sprintf(info, "  Execution Time : %.2f ms\n", processing_time);
        AddTextToResults(info);
        
        strcpy(perf_data[perf_count].name, "MPI");
        perf_data[perf_count].time_ms = processing_time;
        perf_data[perf_count].is_available = 1;
        perf_count++;
        
        SaveImageAndHistogram(output, g_imageWidth, g_imageHeight, filter_channels[filter_idx],
                             "mpi", filter_suffix[filter_idx], processing_time, "");
        free(output);
        
        // CUDA
        AddTextToResults("\n[4] CUDA GPU PROCESSING (Simulated)\n");
        AddTextToResults("--------------------------------------------------------------------------------\n");
        
        output = (unsigned char*)malloc(output_size);
        start = clock();
        filter_cuda_gpu(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels, filter_idx);
        end = clock();
        processing_time = (double)(end - start) / CLOCKS_PER_SEC * 1000;
        
        sprintf(info, "  Execution Time : %.2f ms\n", processing_time);
        AddTextToResults(info);
        
        strcpy(perf_data[perf_count].name, "CUDA");
        perf_data[perf_count].time_ms = processing_time;
        perf_data[perf_count].is_available = 1;
        perf_count++;
        
        SaveImageAndHistogram(output, g_imageWidth, g_imageHeight, filter_channels[filter_idx],
                             "cuda", filter_suffix[filter_idx], processing_time, "");
        
        // Display sequential result in output preview
        char seq_file[512];
        sprintf(seq_file, "%s\\sequential\\sequential_%s.jpg", g_baseOutputDir, filter_suffix[filter_idx]);
        unsigned char *seq_output = stbi_load(seq_file, &g_imageWidth, &g_imageHeight, &g_imageChannels, 0);
        if (seq_output) {
            DisplayImageInPreview(hOutputPreview, &hOutputBitmap, seq_output, 
                                 g_imageWidth, g_imageHeight, filter_channels[filter_idx]);
            stbi_image_free(seq_output);
        }
        free(output);
        
        // Create performance comparison chart
        AddTextToResults("\nPERFORMANCE COMPARISON CHART\n");
        AddTextToResults("--------------------------------------------------------------------------------\n");
        
        char chart_file[512];
        sprintf(chart_file, "%s\\performance_chart_%s.jpg", g_baseOutputDir, filter_suffix[filter_idx]);
        CreatePerformanceChart(perf_data, perf_count, chart_file, filter_names[filter_idx]);
        
        sprintf(info, "  Chart saved: %s\n", chart_file);
        AddTextToResults(info);
        
        // Find fastest method
        double fastest_time = perf_data[0].time_ms;
        char fastest_name[20];
        strcpy(fastest_name, perf_data[0].name);
        for (int i = 1; i < perf_count; i++) {
            if (perf_data[i].time_ms < fastest_time) {
                fastest_time = perf_data[i].time_ms;
                strcpy(fastest_name, perf_data[i].name);
            }
        }
        
        AddTextToResults("\n  ========== SUMMARY ==========\n");
        sprintf(info, "  Fastest Method: %s (%.2f ms)\n", fastest_name, fastest_time);
        AddTextToResults(info);
        
        AddTextToResults("\n  Speedup Analysis:\n");
        double baseline = perf_data[0].time_ms;
        for (int i = 0; i < perf_count; i++) {
            double speedup = baseline / perf_data[i].time_ms;
            sprintf(info, "    %-10s: %.2fx faster\n", perf_data[i].name, speedup);
            AddTextToResults(info);
        }
        
        AddTextToResults("\n================================================================================\n");
        
    } else {
        // Individual method processing
        const char *methods[] = {"sequential", "openmp", "mpi", "cuda"};
        const char *method_names[] = {"SEQUENTIAL", "OPENMP", "MPI", "CUDA"};
        
        int method = method_idx - 1;
        if (method >= 0 && method < 4) {
            AddTextToResults("PROCESSING RESULTS\n");
            AddTextToResults("================================================================================\n");
            sprintf(info, "  Method: %s\n", method_names[method]);
            AddTextToResults(info);
            AddTextToResults("--------------------------------------------------------------------------------\n\n");
            
            int output_size = filter_channels[filter_idx] * pixel_count;
            output = (unsigned char*)malloc(output_size);
            
            start = clock();
            if (method == 0) {
                if (filter_idx == 0) filter_blackwhite(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
                else if (filter_idx == 1) filter_radiology(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
                else filter_surveillance(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
            }
            else if (method == 1) {
                #ifdef _OPENMP
                if (filter_idx == 0) filter_blackwhite_omp(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
                else if (filter_idx == 1) filter_radiology_omp(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
                else filter_surveillance_omp(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels);
                #endif
            }
            else if (method == 2) {
                filter_mpi_parallel(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels, filter_idx);
            }
            else if (method == 3) {
                filter_cuda_gpu(g_imageData, output, g_imageWidth, g_imageHeight, g_imageChannels, filter_idx);
            }
            end = clock();
            processing_time = (double)(end - start) / CLOCKS_PER_SEC * 1000;
            
            sprintf(info, "  Execution Time: %.2f ms\n", processing_time);
            AddTextToResults(info);
            
            SaveImageAndHistogram(output, g_imageWidth, g_imageHeight, filter_channels[filter_idx],
                                 methods[method], filter_suffix[filter_idx], processing_time, "");
            
            // Display output image and its histogram
            DisplayImageInPreview(hOutputPreview, &hOutputBitmap, output, 
                                 g_imageWidth, g_imageHeight, filter_channels[filter_idx]);
            DisplayHistogramInPreview(output, g_imageWidth, g_imageHeight, filter_channels[filter_idx]);
            
            free(output);
            
            AddTextToResults("\n================================================================================\n");
        }
    }
    
    // ===== FINAL SUMMARY =====
    AddTextToResults("\nPROCESSING COMPLETE\n");
    AddTextToResults("================================================================================\n\n");
    
    sprintf(info, "  Output Folder: %s\n", g_baseOutputDir);
    AddTextToResults(info);
    AddTextToResults("\n  Generated:\n");
    AddTextToResults("    - Processed images (method folders)\n");
    AddTextToResults("    - Histogram visualizations\n");
    AddTextToResults("    - Performance chart (Compare All mode)\n");
    AddTextToResults("    - Detailed info files\n");
    AddTextToResults("\n  Use 'Open Output Folder' to view all files.\n");
    
    SetWindowTextA(hStatusBar, "Processing complete - Check output folder");
}

// ==================== WINDOW PROCEDURE ====================

LRESULT CALLBACK WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_COMMAND:
            if (LOWORD(wParam) == 1) {  // Load Image
                OPENFILENAMEA ofn;
                char fileName[512] = "";
                
                ZeroMemory(&ofn, sizeof(ofn));
                ofn.lStructSize = sizeof(ofn);
                ofn.hwndOwner = hWnd;
                ofn.lpstrFilter = "Image Files\0*.jpg;*.jpeg;*.png;*.bmp;*.tga\0All Files\0*.*\0";
                ofn.lpstrFile = fileName;
                ofn.nMaxFile = sizeof(fileName);
                ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST;
                ofn.lpstrTitle = "Select an Image File";
                
                if (GetOpenFileNameA(&ofn)) {
                    strcpy(g_currentImagePath, fileName);
                    
                    if (g_imageData) {
                        stbi_image_free(g_imageData);
                    }
                    
                    g_imageData = stbi_load(fileName, &g_imageWidth, &g_imageHeight, &g_imageChannels, 0);
                    
                    if (g_imageData) {
                        char msg[512];
                        ClearResults();
                        sprintf(msg, "SUCCESS: Image loaded successfully\n\n");
                        AddTextToResults(msg);
                        sprintf(msg, "  File: %s\n", fileName);
                        AddTextToResults(msg);
                        sprintf(msg, "  Dimensions: %d x %d pixels\n", g_imageWidth, g_imageHeight);
                        AddTextToResults(msg);
                        sprintf(msg, "  Channels: %d\n\n", g_imageChannels);
                        AddTextToResults(msg);
                        AddTextToResults("Select filter and method, then click PROCESS IMAGE.\n");
                        
                        DisplayImageInPreview(hImagePreview, &hCurrentBitmap, g_imageData, 
                                             g_imageWidth, g_imageHeight, g_imageChannels);
                        DisplayHistogramInPreview(g_imageData, g_imageWidth, g_imageHeight, g_imageChannels);
                        SetWindowTextA(hStatusBar, "Image loaded successfully");
                    } else {
                        AddTextToResults("ERROR: Failed to load image.\n");
                        SetWindowTextA(hStatusBar, "Error loading image");
                    }
                }
            }
            else if (LOWORD(wParam) == 2) {  // Process
                ProcessImage();
            }
            else if (LOWORD(wParam) == 3) {  // Clear
                ClearResults();
                AddTextToResults("============================================================================\n");
                AddTextToResults("           PROFESSIONAL IMAGE PROCESSING SUITE                              \n");
                AddTextToResults("============================================================================\n\n");
                
                AddTextToResults("INSTRUCTIONS\n");
                AddTextToResults("----------------------------------------------------------------------------\n");
                AddTextToResults("  1. Click LOAD IMAGE to select an image\n");
                AddTextToResults("  2. Choose a filter (Black & White, Radiology, Surveillance)\n");
                AddTextToResults("  3. Select processing method:\n");
                AddTextToResults("     - Compare All Methods - Benchmarks all 4 with chart\n");
                AddTextToResults("     - Individual methods for specific processing\n");
                AddTextToResults("  4. Click PROCESS IMAGE to start\n");
                AddTextToResults("  5. Results show execution time and speedup analysis\n");
                AddTextToResults("  6. Use OPEN OUTPUT FOLDER to view all files\n");
                AddTextToResults("----------------------------------------------------------------------------\n\n");
                AddTextToResults("Ready. Load an image to begin.\n");
                SetWindowTextA(hStatusBar, "Ready");
            }
            else if (LOWORD(wParam) == 4) {  // Open Folder
                OpenOutputFolder();
            }
            break;
            
        case WM_DESTROY:
            if (g_imageData) stbi_image_free(g_imageData);
            if (hCurrentBitmap) DeleteObject(hCurrentBitmap);
            if (hOutputBitmap) DeleteObject(hOutputBitmap);
            if (hHistogramBitmap) DeleteObject(hHistogramBitmap);
            PostQuitMessage(0);
            break;
            
        default:
            return DefWindowProc(hWnd, msg, wParam, lParam);
    }
    return 0;
}

// ==================== MAIN FUNCTION ====================

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPSTR lpCmdLine, int nCmdShow) {
    // Create window class
    WNDCLASSEXA wc = {0};
    wc.cbSize = sizeof(WNDCLASSEXA);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = "ImageProcessorClass";
    
    RegisterClassExA(&wc);
    
    // Create main window
    hMainWindow = CreateWindowExA(0, "ImageProcessorClass", 
                                  "Image Processing Suite | Sequential | OpenMP | MPI | CUDA",
                                  WS_OVERLAPPEDWINDOW, CW_USEDEFAULT, CW_USEDEFAULT, 1350, 850,
                                  NULL, NULL, hInstance, NULL);
    
    if (!hMainWindow) return 1;
    
    // Create fonts
    HFONT hTitleFont = CreateFontA(14, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, 
                                   ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   DEFAULT_QUALITY, FF_DONTCARE, "Segoe UI");
    HFONT hLabelFont = CreateFontA(10, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, 
                                   ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                   DEFAULT_QUALITY, FF_DONTCARE, "Segoe UI");
    
    // Create controls
    HWND hTitle = CreateWindowA("STATIC", "IMAGE PROCESSING SUITE", 
                                WS_VISIBLE | WS_CHILD | SS_CENTER,
                                10, 5, 300, 25, hMainWindow, NULL, hInstance, NULL);
    SendMessage(hTitle, WM_SETFONT, (WPARAM)hTitleFont, TRUE);
    
    CreateWindowA("BUTTON", "LOAD", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                  10, 40, 80, 30, hMainWindow, (HMENU)1, hInstance, NULL);
    
    CreateWindowA("BUTTON", "PROCESS", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                  95, 40, 80, 30, hMainWindow, (HMENU)2, hInstance, NULL);
    
    CreateWindowA("BUTTON", "CLEAR", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                  180, 40, 60, 30, hMainWindow, (HMENU)3, hInstance, NULL);
    
    CreateWindowA("BUTTON", "OPEN OUTPUT", WS_VISIBLE | WS_CHILD | BS_PUSHBUTTON,
                  245, 40, 90, 30, hMainWindow, (HMENU)4, hInstance, NULL);
    
    CreateWindowA("STATIC", "FILTER:", WS_VISIBLE | WS_CHILD,
                  350, 48, 40, 20, hMainWindow, NULL, hInstance, NULL);
    
    hFilterCombo = CreateWindowA("COMBOBOX", "", WS_VISIBLE | WS_CHILD | CBS_DROPDOWNLIST,
                                 395, 45, 150, 100, hMainWindow, NULL, hInstance, NULL);
    SendMessageA(hFilterCombo, CB_ADDSTRING, 0, (LPARAM)"Black & White");
    SendMessageA(hFilterCombo, CB_ADDSTRING, 0, (LPARAM)"Radiology");
    SendMessageA(hFilterCombo, CB_ADDSTRING, 0, (LPARAM)"Surveillance");
    SendMessageA(hFilterCombo, CB_SETCURSEL, 0, 0);
    
    CreateWindowA("STATIC", "METHOD:", WS_VISIBLE | WS_CHILD,
                  560, 48, 50, 20, hMainWindow, NULL, hInstance, NULL);
    
    hMethodCombo = CreateWindowA("COMBOBOX", "", WS_VISIBLE | WS_CHILD | CBS_DROPDOWNLIST,
                                 615, 45, 220, 150, hMainWindow, NULL, hInstance, NULL);
    SendMessageA(hMethodCombo, CB_ADDSTRING, 0, (LPARAM)"Compare All Methods");
    SendMessageA(hMethodCombo, CB_ADDSTRING, 0, (LPARAM)"Sequential");
    SendMessageA(hMethodCombo, CB_ADDSTRING, 0, (LPARAM)"OpenMP");
    SendMessageA(hMethodCombo, CB_ADDSTRING, 0, (LPARAM)"MPI");
    SendMessageA(hMethodCombo, CB_ADDSTRING, 0, (LPARAM)"CUDA");
    SendMessageA(hMethodCombo, CB_SETCURSEL, 0, 0);
    
    // INPUT IMAGE
    CreateWindowA("STATIC", "INPUT IMAGE", WS_VISIBLE | WS_CHILD | SS_CENTER | SS_ETCHEDFRAME,
                  10, 85, 300, 22, hMainWindow, NULL, hInstance, NULL);
    
    hImagePreview = CreateWindowA("STATIC", "", WS_VISIBLE | WS_CHILD | SS_CENTERIMAGE | SS_BITMAP | SS_SUNKEN,
                                   10, 110, 300, 250, hMainWindow, NULL, hInstance, NULL);
    
    // OUTPUT IMAGE
    CreateWindowA("STATIC", "OUTPUT IMAGE", WS_VISIBLE | WS_CHILD | SS_CENTER | SS_ETCHEDFRAME,
                  320, 85, 300, 22, hMainWindow, NULL, hInstance, NULL);
    
    hOutputPreview = CreateWindowA("STATIC", "", WS_VISIBLE | WS_CHILD | SS_CENTERIMAGE | SS_BITMAP | SS_SUNKEN,
                                    320, 110, 300, 250, hMainWindow, NULL, hInstance, NULL);
    
    // HISTOGRAM PREVIEW
    CreateWindowA("STATIC", "HISTOGRAM", WS_VISIBLE | WS_CHILD | SS_CENTER | SS_ETCHEDFRAME,
                  630, 85, 300, 22, hMainWindow, NULL, hInstance, NULL);
    
    hHistogramPreview = CreateWindowA("STATIC", "", WS_VISIBLE | WS_CHILD | SS_CENTERIMAGE | SS_BITMAP | SS_SUNKEN,
                                       630, 110, 300, 250, hMainWindow, NULL, hInstance, NULL);
    
    // RESULTS area
    CreateWindowA("STATIC", "RESULTS & EXECUTION INFO", WS_VISIBLE | WS_CHILD | SS_CENTER | SS_ETCHEDFRAME,
                  10, 375, 1320, 22, hMainWindow, NULL, hInstance, NULL);
    
    hResultEdit = CreateWindowA("EDIT", "", WS_VISIBLE | WS_CHILD | ES_MULTILINE | ES_READONLY | WS_VSCROLL | ES_AUTOVSCROLL,
                                10, 400, 1320, 400, hMainWindow, NULL, hInstance, NULL);
    
    HFONT hMonoFont = CreateFontA(10, 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE, 
                                  ANSI_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                                  DEFAULT_QUALITY, FIXED_PITCH | FF_MODERN, "Consolas");
    SendMessage(hResultEdit, WM_SETFONT, (WPARAM)hMonoFont, TRUE);
    
    hStatusBar = CreateWindowA("STATIC", "Ready - Load an image", 
                               WS_VISIBLE | WS_CHILD | SS_SUNKEN,
                               0, 810, 1350, 22, hMainWindow, NULL, hInstance, NULL);
    
    // Create output directory
    #ifdef _WIN32
    sprintf(g_baseOutputDir, "%s\\ImageProcessingResults", getenv("USERPROFILE"));
    CreateDirectoryA(g_baseOutputDir, NULL);
    #endif
    
    // Welcome message
    ClearResults();
    AddTextToResults("============================================================================\n");
    AddTextToResults("              IMAGE PROCESSING SUITE - READY                                 \n");
    AddTextToResults("============================================================================\n\n");
    
    #ifdef _OPENMP
    char sysinfo[256];
    sprintf(sysinfo, "System: OpenMP enabled (%d threads) | MPI Simulated | CUDA Simulated\n", omp_get_max_threads());
    AddTextToResults(sysinfo);
    #else
    AddTextToResults("System: OpenMP disabled | MPI Simulated | CUDA Simulated\n");
    #endif
    AddTextToResults("\nInstructions:\n");
    AddTextToResults("1. Click LOAD to select an image\n");
    AddTextToResults("2. Choose filter and method\n");
    AddTextToResults("3. Click PROCESS to start\n");
    AddTextToResults("4. Results show execution time and speedup\n\n");
    AddTextToResults("Ready. Load an image to begin.\n");
    
    ShowWindow(hMainWindow, nCmdShow);
    UpdateWindow(hMainWindow);
    
    MSG msg;
    while (GetMessage(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    
    return 0;
}