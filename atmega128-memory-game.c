#ifndef F_CPU
#define F_CPU 16000000UL
#endif
#include <avr/io.h>
#include <stdlib.h>
#include <util/delay.h>

// --- [핀 설정] ---
#define BUZZER_PIN 4 // PB4

// --- [모양 데이터] ---
static const uint8_t shapes[7][8] = {
    {0x00, 0x66, 0xFF, 0xFF, 0xFF, 0x7E, 0x3C, 0x18}, // 하트
    {0x18, 0x3C, 0x7E, 0xFF, 0x18, 0x18, 0x18, 0x18}, // 화살표
    {0x3C, 0x42, 0xA5, 0x81, 0xA5, 0x99, 0x42, 0x3C}, // 스마일
    {0x3C, 0x42, 0xA5, 0x81, 0x99, 0xA5, 0x42, 0x3C}, // 슬픔
    {0x3C, 0x42, 0xA5, 0x81, 0xBD, 0x81, 0x42, 0x3C}, // 화남
    {0x3C, 0x42, 0x81, 0x81, 0x81, 0x81, 0x42, 0x3C}, // 동그라미
    {0xFF, 0x81, 0x81, 0x81, 0x81, 0x81, 0x81, 0xFF}  // 네모
};

// --- [FND 숫자 데이터] ---
static const uint8_t fnd_numbers[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x27, 0x7F, 0x6F};

// --- [FND 글자 데이터] ---
unsigned char fnd_char_g = 0x6F;
unsigned char fnd_char_O = 0x3F;
unsigned char fnd_char_d = 0x5E;

// FAIL 글자
unsigned char char_f = 0x71; // F
unsigned char char_a = 0x77; // A
unsigned char char_i = 0x30; // I
unsigned char char_L = 0x38; // L

static uint8_t user_canvas[8] = {0, 0, 0, 0, 0, 0, 0, 0};

// --- [소리 함수: 삑] ---
static void beep(void)
{
    for (int i = 0; i < 30; i++) {
        PORTB |= (1 << BUZZER_PIN);
        _delay_us(400);
        PORTB &= ~(1 << BUZZER_PIN);
        _delay_us(400);
    }
}

// --- [축하 멜로디] ---
static void play_victory_melody(void)
{
    for (int t = 0; t < 4; t++) {
        for (int i = 0; i < 100; i++) {
            PORTB |= (1 << BUZZER_PIN);
            switch (t) {
            case 0:
                _delay_us(1911);
                break;
            case 1:
                _delay_us(1516);
                break;
            case 2:
                _delay_us(1275);
                break;
            case 3:
                _delay_us(955);
                break;
            }
            PORTB &= ~(1 << BUZZER_PIN);
            switch (t) {
            case 0:
                _delay_us(1911);
                break;
            case 1:
                _delay_us(1516);
                break;
            case 2:
                _delay_us(1275);
                break;
            case 3:
                _delay_us(955);
                break;
            }
        }
        _delay_ms(50);
    }
}

// 부저를 울리는 동안 7세그먼트의 자릿수를 순서대로 갱신합니다.
// pitch: 음 높이 (delay us), cycles: 길이, show_fail: 1이면 FAIL표시/0이면 점수표시, score: 점수
static void play_tone_with_display(int pitch, int cycles, int show_fail, int score)
{
    int digit_scan = 0; // FND 자리수 스캔용 변수
    // 점수 자릿수 미리 계산
    int s100 = score / 100;
    int s10 = (score / 10) % 10;
    int s1 = score % 10;

    for (int i = 0; i < cycles; i++) {
        // 1. 부저 켜기
        PORTB |= (1 << BUZZER_PIN);
        // 2. 부저 켜진 동안 FND 한 자리 켜기 (시분할)
        PORTC = 0x00;
        PORTG = 0x00;    // 잔상 제거
        if (show_fail) { // FAIL 모드
            if (digit_scan == 0) {
                PORTC = char_L;
                PORTG = 0x01;
            } // L
            else if (digit_scan == 1) {
                PORTC = char_i;
                PORTG = 0x02;
            } // I
            else if (digit_scan == 2) {
                PORTC = char_a;
                PORTG = 0x04;
            } // A
            else if (digit_scan == 3) {
                PORTC = char_f;
                PORTG = 0x08;
            }    // F
        } else { // 점수 모드
            if (digit_scan == 0) {
                PORTC = fnd_numbers[s1];
                PORTG = 0x01;
            } else if (digit_scan == 1) {
                PORTC = fnd_numbers[s10];
                PORTG = 0x02;
            } else if (digit_scan == 2 && score >= 100) {
                PORTC = fnd_numbers[s100];
                PORTG = 0x04;
            }
        }

        // 3. 음 높이만큼 대기 (이 시간 동안 부저도 울리고 FND도 켜짐)
        for (int d = 0; d < pitch; d += 10)
            _delay_us(10); // 가변 delay 흉내

        // 4. 부저 끄기 + FND 끄기
        PORTB &= ~(1 << BUZZER_PIN);
        PORTC = 0x00;
        PORTG = 0x00;

        // 5. 음 높이만큼 대기
        for (int d = 0; d < pitch; d += 10)
            _delay_us(10);
        // 다음 자릿수로 이동 (0->1->2->3)
        digit_scan++;
        if (digit_scan > 3)
            digit_scan = 0;
    }
}

static void ADC_Init(void)
{
    ADMUX = 0x00;
    ADCSRA = (1 << ADEN) | (1 << ADPS2) | (1 << ADPS1) | (1 << ADPS0);
}
static int read_ADC(void)
{
    ADCSRA |= (1 << ADSC);
    while (ADCSRA & (1 << ADSC))
        ;
    return ADC;
}

// 점수 계산
static int calculate_completion(int shape_idx)
{
    int matched = 0;
    int marked = 0;

    for (int row = 0; row < 8; ++row) {
        uint8_t target = shapes[shape_idx][row];
        uint8_t input = user_canvas[row];
        for (uint8_t mask = 1; mask != 0; mask <<= 1) {
            if ((target | input) & mask) {
                ++marked;
            }
            if ((target & input) & mask) {
                ++matched;
            }
        }
    }

    return marked == 0 ? 0 : matched * 100 / marked;
}

int main(void)
{
    // 포트 설정
    DDRA = 0xFF;
    DDRD = 0xFF;
    DDRC = 0xFF;
    DDRG = 0x0F;
    DDRB |= (1 << BUZZER_PIN);
    DDRE &= ~((1 << 4) | (1 << 5));
    PORTE |= (1 << 4) | (1 << 5);

    ADC_Init();

    while (1) {
        // 랜덤 시드 설정
        int noise_seed = 0;
        for (int k = 0; k < 30; k++) {
            noise_seed += read_ADC();
            _delay_us(100);
        }
        srand(noise_seed);
        int warmup = noise_seed % 50;
        for (int k = 0; k < warmup; k++)
            rand();

        int lucky_shape = rand() % 7;
        int lives = 8;
        int game_active = 1;

        for (int i = 0; i < 8; i++)
            user_canvas[i] = 0;
        // [1단계] 정답 보여주기
        PORTG = 0x01;
        for (int sec = 5; sec >= 1; sec--) {
            PORTC = fnd_numbers[sec];
            for (int frame = 0; frame < 62; frame++) {
                for (int row = 0; row < 8; row++) {
                    PORTA = ~(1 << row);
                    PORTD = shapes[lucky_shape][row];
                    _delay_ms(2);
                    PORTD = 0x00;
                }
            }
        }
        PORTC = 0x00;
        PORTG = 0x00;

        // [2단계] 게임 시작
        int cur_row = 0;
        int cur_col = 0;
        int blink_timer = 0;
        uint8_t prev_sw1 = 1;
        int sw2_press_timer = 0;

        while (game_active) {
            // 화면 출력 (매트릭스 + FND)
            for (int row = 0; row < 8; row++) {
                PORTA = ~(1 << row);
                unsigned char display_data = user_canvas[row];
                if (row == cur_row && blink_timer < 20)
                    display_data |= (1 << cur_col);
                PORTD = display_data;

                // 남은 목숨 표시
                PORTC = 0x00;
                PORTG = 0x00;
                if (row < 4) {
                    PORTC = fnd_numbers[lives];
                    PORTG = 0x01;
                }

                _delay_ms(2);
                PORTD = 0x00;
                PORTG = 0x00;
            }
            // 목숨 LED
            PORTD = 0x00;
            unsigned char life_leds = 0;
            for (int k = 0; k < lives; k++)
                life_leds |= (1 << k);
            PORTA = ~life_leds;
            _delay_ms(1);
            PORTA = 0xFF;

            blink_timer++;
            if (blink_timer > 40)
                blink_timer = 0;

            // 버튼 입력
            uint8_t curr_sw1 = (PINE & (1 << 4)) >> 4;
            uint8_t curr_sw2 = (PINE & (1 << 5)) >> 5;

            if (curr_sw1 == 0 && prev_sw1 == 1) { // 스위치 1
                cur_col++;
                if (cur_col > 7) {
                    cur_col = 0;
                    cur_row++;
                    if (cur_row > 7)
                        cur_row = 0;
                }
            }

            if (curr_sw2 == 0) { // 스위치 2 (누르는 중)
                sw2_press_timer++;
                if (sw2_press_timer > 100) { // 2초 꾹 -> 제출
                    game_active = 0;
                    beep();
                }
            } else { // 스위치 2 (뗌)
                if (sw2_press_timer > 0 && sw2_press_timer <= 100) {
                    // 짧게 누름 -> 색칠
                    int target_bit = (shapes[lucky_shape][cur_row] >> cur_col) & 1;
                    int current_bit = (user_canvas[cur_row] >> cur_col) & 1;

                    if (current_bit == 0) { // 켜기
                        user_canvas[cur_row] |= (1 << cur_col);
                        beep(); // 소리 통일
                        if (target_bit == 0)
                            lives--; // 틀리면 목숨 까임
                    } else {         // 끄기
                        user_canvas[cur_row] &= ~(1 << cur_col);
                        beep();
                    }
                }
                sw2_press_timer = 0;
            }

            if (lives <= 0)
                game_active = 0; // 게임 오버 체크

            prev_sw1 = curr_sw1;
        }

        // [3단계] 결과 확인
        int final_score = calculate_completion(lucky_shape);
        PORTA = 0xFF;
        PORTD = 0x00;
        PORTC = 0x00;
        PORTG = 0x00; // 화면 정리

        if (lives > 0 && final_score == 100) {
            // [성공 시] 멜로디 + GOOD
            play_victory_melody();
            for (int k = 0; k < 300; k++) {
                for (int row = 0; row < 8; row++) {
                    PORTC = 0x00;
                    PORTG = 0x00;
                    if (row < 2) {
                        PORTC = fnd_char_d;
                        PORTG = 0x01;
                    } else if (row < 4) {
                        PORTC = fnd_char_O;
                        PORTG = 0x02;
                    } else if (row < 6) {
                        PORTC = fnd_char_O;
                        PORTG = 0x04;
                    } else {
                        PORTC = fnd_char_g;
                        PORTG = 0x08;
                    }
                    _delay_ms(2);
                }
            }
        } else {
            // [실패 시]
            // 1. 소리 나오면서 FAIL/점수 번갈아 보여주기 (시분할)
            // Tone 1 (FAIL 표시)
            play_tone_with_display(1500, 50, 1, final_score); // pitch, len, fail모드, 점수
            _delay_ms(50);
            // Tone 2 (점수 표시) -> 소리와 함께 점수가 뜸
            play_tone_with_display(2000, 50, 0, final_score); // score모드
            _delay_ms(50);
            // Tone 3 (FAIL 표시)
            play_tone_with_display(3000, 80, 1, final_score); // fail모드
            // 2. 소리 끝난 후 6초간 번갈아 보여주기
            int score_100 = final_score / 100;
            int score_10 = (final_score / 10) % 10;
            int score_1 = final_score % 10;

            for (int loop = 0; loop < 6; loop++) { // 6회 반복
                for (int t = 0; t < 125; t++) {    // 약 1초
                    if (loop % 2 == 0) {           // 짝수 초: 점수
                        PORTC = fnd_numbers[score_1];
                        PORTG = 0x01;
                        _delay_ms(2);
                        PORTC = 0x00;
                        PORTC = fnd_numbers[score_10];
                        PORTG = 0x02;
                        _delay_ms(2);
                        PORTC = 0x00;
                        if (final_score >= 100) {
                            PORTC = fnd_numbers[score_100];
                            PORTG = 0x04;
                            _delay_ms(2);
                            PORTC = 0x00;
                        }
                    } else { // 홀수 초: FAIL
                        PORTC = char_L;
                        PORTG = 0x01;
                        _delay_ms(2);
                        PORTC = 0x00;
                        PORTC = char_i;
                        PORTG = 0x02;
                        _delay_ms(2);
                        PORTC = 0x00;
                        PORTC = char_a;
                        PORTG = 0x04;
                        _delay_ms(2);
                        PORTC = 0x00;
                        PORTC = char_f;
                        PORTG = 0x08;
                        _delay_ms(2);
                        PORTC = 0x00;
                    }
                }
            }
        }
        PORTG = 0x00; // 끄고 리셋
        _delay_ms(500);
    }
}
