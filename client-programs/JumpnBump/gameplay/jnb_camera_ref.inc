/* Canonical Mode-18 camera math, also used as the AVR test reference. */
static void jnb_camera_reference(const int16_t *xy,uint16_t *out_x,uint16_t *out_y)
{
    int16_t x=(int16_t)((xy[0] >> 6)-JNB_CAMERA_HALF_W);
    int16_t y=(int16_t)((xy[1] >> 6)-JNB_CAMERA_HALF_H);
    if(x<0)x=0;else if(x>JNB_CAMERA_MAX_X)x=JNB_CAMERA_MAX_X;
    if(y<0)y=0;else if(y>JNB_CAMERA_MAX_Y)y=JNB_CAMERA_MAX_Y;
    *out_x=x;*out_y=y;
}
