#ifndef MahonyAHRS_h
#define MahonyAHRS_h

void MahonyAHRS_NineAxesUpdate(float *q,float Accel_x,float Accel_y,float Accel_z,float Gyro_x,float Gyro_y,float Gyro_z,float Mag_x,float Mag_y,float Mag_z);//MahonyAHRS四元数九轴更新函数
void MahonyAHRS_SixAxesUpdate(float *q,float Accel_x,float Accel_y,float Accel_z,float Gyro_x,float Gyro_y,float Gyro_z);//MahonyAHRS四元数六轴更新函数
void MahonyAHRS_GetAngle(float *q,float *yaw,float *pitch,float *roll);//MahonyAHRS角度计算函数

#endif


/*原始代码*/
////=====================================================================================================
//// MahonyAHRS.h
////=====================================================================================================
////
//// Madgwick's implementation of Mayhony's AHRS algorithm.
//// See: http://www.x-io.co.uk/node/8#open_source_ahrs_and_imu_algorithms
////
//// Date			Author			Notes
//// 29/09/2011	SOH Madgwick    Initial release
//// 02/10/2011	SOH Madgwick	Optimised for reduced CPU load
////
////=====================================================================================================
//#ifndef MahonyAHRS_h
//#define MahonyAHRS_h

////----------------------------------------------------------------------------------------------------
//// Variable declaration

//extern volatile float twoKp;			// 2 * proportional gain (Kp)
//extern volatile float twoKi;			// 2 * integral gain (Ki)
////extern volatile float q0, q1, q2, q3;	// quaternion of sensor frame relative to auxiliary frame

////---------------------------------------------------------------------------------------------------
//// Function declarations

//void MahonyAHRSupdate(float q[4], float gx, float gy, float gz, float ax, float ay, float az, float mx, float my, float mz);
//void MahonyAHRSupdateIMU(float q[4], float gx, float gy, float gz, float ax, float ay, float az);

//#endif
////=====================================================================================================
//// End of file
////=====================================================================================================
