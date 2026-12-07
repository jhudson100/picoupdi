
static const int T_STATE_MACHINE ;
static const int R_STATE_MACHINE ;
static PIO pioT = pio0;
static PIO pioR = pio1;

void initPio(unsigned gpioNumber_, unsigned bitRate){
    //if pioFreq is zero: Stop PIO
    static BOOL pioActive=FALSE;
    static int gpioNumber = -1;
    uint stateMachineT;
    uint stateMachineR;
    uint offsetT;
    uint offsetR;
    const pio_program_t* progT = &sendPio_program;
    const pio_program_t* progR = &recvPio_program;

    if( bitRate==0 ){
        if( !pioActive ){
            return;
        } else {
            pio_sm_set_enabled(pioT,stateMachineT,0);
            pio_sm_set_enabled(pioR,stateMachineR,0);
            pio_remove_program_and_unclaim_sm(progT,pioT,stateMachineT,offsetT);
            pio_remove_program_and_unclaim_sm(progR,pioR,stateMachineR,offsetR);
            gpioNumber = -1;
            return;
        }
    } else {
        if( pioActive ){
            initPio(gpioNumber,0);
        }

        gpioNumber = gpioNumber_;

        pio_claim_free_sm_and_add_program(
            progT, //in
            &pioT,  //out
            &stateMachineT, //out
            &offsetT    //out
        );
        pio_claim_free_sm_and_add_program(
            progR, //in
            &pioR,  //out
            &stateMachineR, //out
            &offsetR    //out
        );

        //This configures the pad for input and output
        //and associates output with pioT.
        pio_gpio_init(pioT,gpioNumber);
        //don't call gpio_init for pioR
        //since pio input does not use the gpio mux
        //and we don't want to switch output away
        //from the transmit pio

        pio_sm_config confT = sendPio_program_get_default_config(offsetT);
        pio_sm_config confR = recvPio_program_get_default_config(offsetR);

        //set clock divider
        //PIO program takes 16 PIO cycles per bit
        sm_config_set_clkdiv( &confT, 1000000.0f*SYSTEM_CLOCK_MHZ/(16.0f*bitRate));
        sm_config_set_clkdiv( &confR, 1000000.0f*SYSTEM_CLOCK_MHZ/(16.0f*bitRate));

        //associate pins with GPIO's
        sm_config_set_in_pins( &confT, gpioNumber );
        sm_config_set_set_pins( &confT, gpioNumber, 1 );
        sm_config_set_out_pins( &confT, gpioNumber, 1 );
        sm_config_set_in_pins( &confR, gpioNumber );

        //join the fifos
        sm_config_set_fifo_join(&confT, PIO_FIFO_JOIN_TX);
        sm_config_set_fifo_join(&confR, PIO_FIFO_JOIN_RX);

        //no need to set shift directions
        //since 'right-shift' is the default

        //apply conf
        pio_sm_init(pioT, stateMachineT, 0, &confT );
        pio_sm_init(pioR, stateMachineR, 0, &confR );

        //start the machines
        pio_sm_set_enabled(pioT,stateMachineT,0);
        pio_sm_set_enabled(pioR,stateMachineR,0);
    }
}


void pioPut(uint32_t v){
    while(pio_sm_is_tx_fifo_full(pioT,stateMachineT)){
    }
    pio_sm_put(pioT,stateMachineT,v);
}

BOOL pioGet(uint32_t* value, unsigned timeoutMS){
    absolute_time_t deadline = make_timeout_time_ms(timeoutMS);

    while(!time_reached(deadline) &&
           pio_sm_is_rx_fifo_empty(pioR,stateMachineR)){
    }
    if( pio_sm_is_rx_fifo_empty(pioR,stateMachineR) )
        return FALSE;
    *value = pio_sm_get(pioR,stateMachineR);
    return TRUE;
}
