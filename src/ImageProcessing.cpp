
#include "ImageProcessing.h"
#include "ColorSpaces.h"
#include "JPEG.h"

#include <cmath>

#include <QDebug>
#include <QString>
#include <QImage>

void imageProcessingFun(const QString& progName, QImage& outImgs, const QImage& inImgs, const QVector<double>& params)
{
	// TO DO
    int X_SIZE = inImgs.width();
    int Y_SIZE = inImgs.height();

    //Prosirivanje slike da bi bila deljiva sa 16
    int X_extra = (16 - X_SIZE % 16) % 16;
    int Y_extra = (16 - Y_SIZE % 16) % 16;
    int X_expanded = X_SIZE + X_extra;
    int Y_expanded = Y_SIZE + Y_extra;

    QImage expandedImg = inImgs.copy(0, 0, X_expanded, Y_expanded);

	/* Create buffers for YUV image */
    uchar* Y_buff = new uchar[X_expanded * Y_expanded];
    char* U_buff = new char[(X_expanded/2) * (Y_expanded/2)];
    char* V_buff = new char[(X_expanded/2) * (Y_expanded/2)];

	/* Create empty output image */
	outImgs = QImage(inImgs.width(), inImgs.height(), inImgs.format());

	/* Convert input image to YUV420 image */
    RGBtoYUV420(expandedImg.bits(), X_expanded, Y_expanded, Y_buff, U_buff, V_buff);

    if(progName == QString("JPEG Encoder"))
	{	
		/* Perform NxN DCT */
        performJPEGEncoding(Y_buff, U_buff, V_buff, X_expanded, Y_expanded, params[0]);
	}

    /* Convert YUV image back to RGB */
    YUV420toRGB(Y_buff, U_buff, V_buff, inImgs.width(), inImgs.height(), outImgs.bits());

    outImgs = QImage("example.jpg");

	/* Delete used memory buffers */
    delete[] Y_buff;
    delete[] U_buff;
    delete[] V_buff;
}

