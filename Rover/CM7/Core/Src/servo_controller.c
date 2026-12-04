#include "servo_controller.h"


static const float W  = 40.5f;   // ancho entre ruedas izq-der
static const float Lf = 18.0f;   // eje delantero al centro
static const float Lr = 25.0f;   // eje trasero al centro

extern uint8_t angle_soil_sensor_servos; //Angulo de brazo

extern TIM_HandleTypeDef htim8;


uint16_t AngleToPulse(float angle) {
	angle = fminf(fmaxf(angle, 0.0f), 180.0f);
	return (uint16_t)(MIN_PULSE_0 + (angle / 180.0f) * (MAX_PULSE_180 - MIN_PULSE_0) + 0.5f);
}

static uint16_t SteeringAngleToPulse(float angle) {       //Para corregir la simetria de los servos jeje
	return AngleToPulse(180.0f - angle);
}

uint8_t ServoMotors_PWM_Init(TIM_HandleTypeDef * htim) {

	//TIM 1 PARA SERVOS DE DIRECCIÓN
	//TIM 8 PARA SERVOS PARA SENSOR DE SUELO

	if (htim->Instance == TIM1) {
		if (HAL_TIM_PWM_Start(htim, TIM_CHANNEL_1) != HAL_OK) {
			return 1;
		}

		if (HAL_TIM_PWM_Start(htim, TIM_CHANNEL_2) != HAL_OK) {
			return 1;
		}

		if (HAL_TIM_PWM_Start(htim, TIM_CHANNEL_3) != HAL_OK) {
			return 1;
		}

		if (HAL_TIM_PWM_Start(htim, TIM_CHANNEL_4) != HAL_OK) {
			return 1;
		}
	} else if (htim ->Instance == TIM8) {
		if (HAL_TIM_PWM_Start(htim, TIM_CHANNEL_1) != HAL_OK) {
			return 1;
		}

		if (HAL_TIM_PWM_Start(htim, TIM_CHANNEL_2) != HAL_OK) {
			return 1;
		}

	}

	return 0;

}

//Va a ser un cambio de 10° cada 110ms para prueba 1

SteeringAngles ChangeRoverDirection(TIM_HandleTypeDef * htim,
							SteeringAngles current_angles, uint8_t direction) {

	SteeringAngles new_angle_steering_servos = current_angles;

	if (direction == RIGHT) {
		if (current_angles.front_left > (THETA_CENTER + 0.5f)) {
			//Venimos de giro a la izquierda: regresamos 10° hacia el centro
			new_angle_steering_servos = MoveLeft(htim, current_angles, -STEP_DEG);
		} else {
			new_angle_steering_servos = MoveRight(htim, current_angles, STEP_DEG);
		}
	} else if (direction == LEFT) {
		if (current_angles.front_right < (THETA_CENTER - 0.5f)) {
			//Venimos de giro a la derecha: regresamos 10° hacia el centro
			new_angle_steering_servos = MoveRight(htim, current_angles, -STEP_DEG);
		} else {
			new_angle_steering_servos = MoveLeft(htim, current_angles, STEP_DEG);
		}
	}

	return new_angle_steering_servos;
}

SteeringAngles MoveRight(TIM_HandleTypeDef * htim,
	SteeringAngles current_angles, float step) {


	SteeringAngles new_angles = {
			.front_right = 0.0f, //Inner (ANGULO BASE PARA GIRO DERECHA)
			.front_left = 0.0f, //Exterior
			.rear_right = 0.0f, //Inner
			.rear_left = 0.0f //Exterior
	};

	float target_front_right = current_angles.front_right - step;

	if (target_front_right >= THETA_MIN && target_front_right <= THETA_CENTER) {

			new_angles.front_right = target_front_right;

			float theta_di = THETA_CENTER - new_angles.front_right;

			if (theta_di > 0.5f) { // Para que no haya divisiones entre 0

				//Fórmulas de Ackermann

				float d = Lf / tanf(theta_di * DEG2RAD);

				float theta_de = atanf(Lf / (d + W)) * RAD2DEG;  // delantera externa
				float theta_ti = atanf(Lr / d) * RAD2DEG;  // trasera interna
				float theta_te = atanf(Lr / (d + W)) * RAD2DEG;  // trasera externa

				//Traseras en sentido contrario a delanteras

				//TODO
				//CHECAR SI SUMA APLICA A GEOMETRÍA FÍSICA DEL ROVER
				new_angles.front_left = THETA_CENTER - theta_de;
				new_angles.rear_right = THETA_CENTER - theta_ti;
				new_angles.rear_left  = THETA_CENTER - theta_te;

			} else {
				new_angles.front_left = THETA_CENTER;
				new_angles.rear_right = THETA_CENTER;
				new_angles.rear_left  = THETA_CENTER;
			}

			new_angles.front_left = fminf(fmaxf(new_angles.front_left, THETA_MIN), THETA_MAX);
			new_angles.rear_right = fminf(fmaxf(new_angles.rear_right, THETA_MIN), THETA_MAX);
			new_angles.rear_left  = fminf(fmaxf(new_angles.rear_left,  THETA_MIN), THETA_MAX);

		} else {
			new_angles.front_right = current_angles.front_right;
			new_angles.front_left = current_angles.front_left;
			new_angles.rear_right = current_angles.rear_right;
			new_angles.rear_left = current_angles.rear_left;
		}

	uint16_t new_front_inner_pulse    = SteeringAngleToPulse(new_angles.front_right);
	uint16_t new_front_exterior_pulse = SteeringAngleToPulse(new_angles.front_left);
	uint16_t new_rear_inner_pulse     = AngleToPulse(new_angles.rear_right);
	uint16_t new_rear_exterior_pulse  = AngleToPulse(new_angles.rear_left);


	__HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_2, new_front_inner_pulse);
	__HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_1, new_front_exterior_pulse);
	__HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_4, new_rear_inner_pulse);
	__HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_3, new_rear_exterior_pulse);

	return new_angles;
}

SteeringAngles MoveLeft(TIM_HandleTypeDef * htim,
	SteeringAngles current_angles, float step) {


	SteeringAngles new_angles = {
				.front_right = 0.0f, //Exterior
				.front_left = 0.0f, //Inner (ANGULO BASE PARA GIRO IZQUIERDA)
				.rear_right = 0.0f, //Exterior
				.rear_left = 0.0f //Inner
	};

	float target_front_left = current_angles.front_left + step;

	if (target_front_left <= THETA_MAX && target_front_left >= THETA_CENTER) {

		new_angles.front_left = target_front_left;

		float theta_di = new_angles.front_left - THETA_CENTER;

		if (theta_di > 0.5f) { // Para que no haya divisiones entre 0

			//Fórmulas de Ackermann

			float d = Lf / tanf(theta_di * DEG2RAD);

			float theta_de = atanf(Lf / (d + W)) * RAD2DEG;  // delantera externa
			float theta_ti = atanf(Lr / d) * RAD2DEG;  // trasera interna
			float theta_te = atanf(Lr / (d + W)) * RAD2DEG;  // trasera externa

			new_angles.front_right = THETA_CENTER + theta_de;
			new_angles.rear_left = THETA_CENTER + theta_ti;
			new_angles.rear_right  = THETA_CENTER + theta_te;

		} else {
			new_angles.front_right = THETA_CENTER;
			new_angles.rear_left = THETA_CENTER;
			new_angles.rear_right  = THETA_CENTER;
		}

		new_angles.front_right = fminf(fmaxf(new_angles.front_right, THETA_MIN), THETA_MAX);
		new_angles.rear_left = fminf(fmaxf(new_angles.rear_left, THETA_MIN), THETA_MAX);
		new_angles.rear_right  = fminf(fmaxf(new_angles.rear_right,  THETA_MIN), THETA_MAX);

	} else {
		new_angles.front_right = current_angles.front_right;
		new_angles.front_left = current_angles.front_left;
		new_angles.rear_right = current_angles.rear_right;
		new_angles.rear_left = current_angles.rear_left;
	}

	uint16_t front_right_pulse = SteeringAngleToPulse(new_angles.front_right);
	uint16_t front_left_pulse  = SteeringAngleToPulse(new_angles.front_left);
	uint16_t rear_right_pulse  = AngleToPulse(new_angles.rear_right);
	uint16_t rear_left_pulse   = AngleToPulse(new_angles.rear_left);

	__HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_2, front_right_pulse);
	__HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_1, front_left_pulse);
	__HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_4, rear_right_pulse);
	__HAL_TIM_SET_COMPARE(htim, TIM_CHANNEL_3, rear_left_pulse);

	return new_angles;
}

void MoveServoUp(void) {
	uint8_t new_angle = fminf(fmaxf((angle_soil_sensor_servos - 45), MIN_ARM_ANGLE), MAX_ARM_ANGLE);

	//uint16_t soil_sensor_servo_pulse = __HAL_TIM_GET_COMPARE(&htim8, TIM_CHANNEL_1);

	angle_soil_sensor_servos = new_angle;

	uint16_t soil_sensor_servo_pulse = AngleToPulse((float) angle_soil_sensor_servos);

	__HAL_TIM_SET_COMPARE(&htim8, TIM_CHANNEL_1, soil_sensor_servo_pulse);

}

void MoveServoDown(void) {
	uint8_t new_angle = fminf(fmaxf((angle_soil_sensor_servos + 45), MIN_ARM_ANGLE), MAX_ARM_ANGLE);

	//uint16_t soil_sensor_servo_pulse = __HAL_TIM_GET_COMPARE(&htim8, TIM_CHANNEL_1);
	angle_soil_sensor_servos = new_angle;

	uint16_t soil_sensor_servo_pulse = AngleToPulse((float) angle_soil_sensor_servos);

	__HAL_TIM_SET_COMPARE(&htim8, TIM_CHANNEL_1, soil_sensor_servo_pulse);

}

