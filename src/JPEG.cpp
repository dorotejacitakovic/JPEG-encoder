#include "JPEG.h"
#include "NxNDCT.h"
#include <math.h>

#include "JPEGBitStreamWriter.h"


#define DEBUG(x) do{ qDebug() << #x << " = " << x;}while(0)



// quantization tables from JPEG Standard, Annex K
uint8_t QuantLuminance[8*8] =
    { 16, 11, 10, 16, 24, 40, 51, 61,
      12, 12, 14, 19, 26, 58, 60, 55,
      14, 13, 16, 24, 40, 57, 69, 56,
      14, 17, 22, 29, 51, 87, 80, 62,
      18, 22, 37, 56, 68,109,103, 77,
      24, 35, 55, 64, 81,104,113, 92,
      49, 64, 78, 87,103,121,120,101,
      72, 92, 95, 98,112,100,103, 99 };
uint8_t QuantChrominance[8*8] =
    { 17, 18, 24, 47, 99, 99, 99, 99,
      18, 21, 26, 66, 99, 99, 99, 99,
      24, 26, 56, 99, 99, 99, 99, 99,
      47, 66, 99, 99, 99, 99, 99, 99,
      99, 99, 99, 99, 99, 99, 99, 99,
      99, 99, 99, 99, 99, 99, 99, 99,
      99, 99, 99, 99, 99, 99, 99, 99,
      99, 99, 99, 99, 99, 99, 99, 99 };

static char quantizationMatrix[64] =
{
    16, 11, 10, 16, 24, 40, 51, 61,
    12, 12, 14, 19, 26, 58, 60, 55,
    14, 13, 16, 24, 40, 57, 69, 56,
    14, 17, 22, 29, 51, 87, 80, 62,
    18, 22, 37, 56, 68, 109, 103, 77,
    24, 35, 55, 64, 81, 104, 113, 92,
    49, 64, 78, 87, 103, 121, 120, 101,
    72, 92, 95, 98, 112, 100, 103, 99
};

struct imageProperties{
    int width;
    int height;
    int16_t* coeffs;
};


void DCTUandV(const char input[], int16_t output[], int N, double* DCTKernel)
{
    double* temp = new double[N*N];
    double* DCTCoefficients = new double[N*N];

    double sum;
    for (int i = 0; i <= N - 1; i++)
    {
        for (int j = 0; j <= N - 1; j++)
        {
            sum = 0;
            for (int k = 0; k <= N - 1; k++)
            {
                sum = sum + DCTKernel[i*N+k] * (input[k*N+j]);
            }
            temp[i*N + j] = sum;
        }
    }

    for (int i = 0; i <= N - 1; i++)
    {
        for (int j = 0; j <= N - 1; j++)
        {
            sum = 0;
            for (int k = 0; k <= N - 1; k++)
            {
                sum = sum + temp[i*N+k] * DCTKernel[j*N+k];
            }
            DCTCoefficients[i*N+j] = sum;
        }
    }

    for(int i = 0; i < N*N; i++)
    {
        output[i] = floor(DCTCoefficients[i]+0.5);
    }

    delete[] temp;
    delete[] DCTCoefficients;

    return;
}

uint8_t quantQuality(uint8_t quant, uint8_t quality) {
    // Convert to an internal JPEG quality factor, formula taken from libjpeg
    int16_t q = quality < 50 ? 5000 / quality : 200 - quality * 2;
    return clamp((quant * q + 50) / 100, 1, 255);
}

//Funkcija pretvara 2D blok(8x8) u 1D niz
static void doZigZag(int16_t block[], uint8_t quantizationBlock[], int N, int DCTorQuantization)
{
    /* TO DO */
    int16_t temp[64];           //Pravi se kopija originalnog bloka pre nego sto se krene u menjanje redosleda elemnata
    for(int i=0; i<64; i++){
        temp[i] = block[i];
    }

    int currNum = 0;
    int currDiagonalWidth = 1;
    int i;
    int row;
    int col;

    //Prva polovina matrice(gornji deo)
    while(currDiagonalWidth < N){
        for(i = 0; i < currDiagonalWidth; i++){
            if(currDiagonalWidth % 2 == 1){     //kretanje gore
                row = currDiagonalWidth - i - 1;
                col = i;
            }else{      //kretanje dole
                row = i;
                col = currDiagonalWidth - i - 1;
            }
            //Upis u linearni niz
            block[currNum] = temp[row*N + col];
            currNum++;
        }
        currDiagonalWidth++;
    }
    while(currDiagonalWidth > 0){
        for(i = currDiagonalWidth; i > 0; i--){
            if(currDiagonalWidth % 2 == 1){
                row = N - currDiagonalWidth + i - 1;
                col = N - i;
            }else{
                row = N - i;
                col = N - currDiagonalWidth + i - 1;
            }
            block[currNum] = temp[row*N + col];
            currNum++;
        }
        currDiagonalWidth--;
    }
}

/* perform DCT */
imageProperties performDCT(char input[], int xSize, int ySize, int N, uint8_t quality, bool quantType)
{
    // TO DO
    imageProperties prop;   //instanca strukture
    prop.width = xSize;
    prop.height = ySize;
    prop.coeffs = new int16_t[xSize * ySize];       //cuvaju se svi blokovi(64 koeficijenata)

    //Generisanje DCT matrice
    double* DCTkernel = new double[N*N];
    GenerateDCTmatrix(DCTkernel, N);

    //Skalirana kvantizaciona tabela u zavisnosti od quality paramtera
    uint8_t scaleQuantTable[64];
    uint8_t* baseTable;

    if(quantType == 1){
        baseTable = QuantChrominance;   //za U i V
    }else{
        baseTable = QuantLuminance;     //za Y => quantType = 0
    }

    //Prilagodjavanje kvantizacione tabele kvalitetu
    for(int k=0; k<64; k++){
        scaleQuantTable[k] = quantQuality(baseTable[k], quality);
    }

    int16_t dctOutput[64];      //rezultat DCT jednog bloka
    char inBlock[64];           //ulazni blok

    //Prolazak kroz sliku u blokovima 8x8
    for(int j=0; j<ySize; j+=N){
        for(int i=0; i<xSize; i+=N){

            //Punjenje inBloka podacima iz ulaznog niza
            for(int y=0; y<N; y++){
                for(int x=0; x<N; x++){
                    //Za Y komponentu se pomera opseg (-128)
                    if(quantType == 0){
                        inBlock[y*N + x] = (char)((int)((uchar)input[(j+y)*xSize + i+x]) - 128);
                    }else{
                        inBlock[y*N + x] = input[(j+y)*xSize + i +x];
                    }
                }
            }

            //DCT transformacija
            if(quantType == 0){
                DCT(inBlock, dctOutput, N, DCTkernel);
            }else{
                DCTUandV(inBlock, dctOutput, N, DCTkernel);
            }

            //Kvantizacija (deljenje sa tabelom - gubitak detalja)
            for(int k=0; k<N*N; k++){
                dctOutput[k] = round((double)dctOutput[k] / scaleQuantTable[k]);
            }

            //Zig-zag transformacija(2D -> 1D)
            doZigZag(dctOutput, scaleQuantTable, N, 0);

            //Upis bloka u niz
            for(int k=0; k<64; k++){
                prop.coeffs[((j/N)*(xSize/N) + (i/N))*64 + k] = dctOutput[k];
            }
        }
    }
    delete[] DCTkernel;

    return prop;
}

//JPEGBitStreamWriter streamer("example.jpg");
void performJPEGEncoding(uchar Y_buff[], char U_buff[], char V_buff[], int xSize, int ySize, int quality)
{
	DEBUG(quality);
	
	
    auto s = new JPEGBitStreamWriter("example.jpg");
	// TO DO

    int N=8;

    //Izvrsavanje DCT-a i kvantizacije za svaki kanal posebno
    imageProperties Y_prop = performDCT((char*)Y_buff, xSize, ySize, N, quality, 0);
    imageProperties U_prop = performDCT(U_buff, xSize/2, ySize/2, N, quality, 1);
    imageProperties V_prop = performDCT(V_buff, xSize/2, ySize/2, N, quality, 1);

    s->writeHeader();

    uint8_t lumZigZag[64];      //cuva se kvantizaciona tabela za Y u zig-zag redosledu
    uint8_t chrZigZag[64];      //cuva se kvantizaciona tabela za U i V
    int16_t temp[64];           //pomocni niz, nad njemu se radi zig-zag

    //Luminance - Y
    for(int i=0; i<64; i++){
        temp[i] =quantQuality(QuantLuminance[i], quality);
    }
    //Zig-zag transformacija tabele
    doZigZag(temp, nullptr, 8, 0);

    for(int i=0; i<64; i++){
        lumZigZag[i] = (uint8_t)temp[i];
    }

    //Chrominance - U i V
    for(int i=0; i<64; i++){
        temp[i] = quantQuality(QuantChrominance[i], quality);
    }

    doZigZag(temp, nullptr, 8, 0);

    for(int i=0; i<64; i++){
        chrZigZag[i] = (uint8_t)temp[i];
    }

    s->writeQuantizationTables(lumZigZag, chrZigZag);
    s->writeImageInfo(xSize, ySize);
    s->writeHuffmanTables();

    int16_t jedanBlok[64];

    //Y ima 4 bloka 8x8
    for(int j=0; j<ySize; j+=16){
        for(int i=0; i<xSize; i+=16){
            //4 Y bloka
            for(int yb=0; yb<2; yb++){
                for(int xb=0; xb<2; xb++){
                    //Indeks bloka u Y_prop.coeffs
                    int Y_block = ((j/8 + yb) * (xSize/8)) + (i/8 + xb);

                    //Kreira se jedan blok(64 koeficijenata)
                    for(int k=0; k<64; k++){
                        //Uzima se jedan blok iz niza i zapisuje se u JPEG fajl
                        jedanBlok[k] = Y_prop.coeffs[Y_block*64 + k];
                    }

                    s->writeBlockY(jedanBlok);
                }
            }

            //1 U blok
            int U_block = ((j/16) * (xSize/2)/8) + (i/16);
            for(int k=0; k<64; k++){
                jedanBlok[k] = U_prop.coeffs[U_block*64 + k];
            }

            s->writeBlockU(jedanBlok);

            //1 V blok
            int V_block = ((j/16) * (xSize/2)/8) + (i/16);
            for(int k=0; k<64; k++){
                jedanBlok[k] = V_prop.coeffs[V_block*64 + k];
            }

            s->writeBlockV(jedanBlok);
        }
    }

    s->finishStream();

    delete[] Y_prop.coeffs;
    delete[] U_prop.coeffs;
    delete[] V_prop.coeffs;

    delete s;

}
