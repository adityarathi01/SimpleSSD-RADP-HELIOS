#include <string.h>
void score(double * input, double * output) {
    double var0[2];
    if (input[6] <= 0.5) {
        if (input[8] <= 2.5) {
            if (input[10] <= 1.5) {
                if (input[7] <= 0.5) {
                    if (input[8] <= 0.0) {
                        memcpy(var0, (double[]){0.0, 1.0}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.16351606805293006, 0.8364839319470699}, 2 * sizeof(double));
                    }
                } else {
                    if (input[8] <= 1.5) {
                        memcpy(var0, (double[]){0.9459881481102251, 0.054011851889774865}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.7053425339688412, 0.29465746603115883}, 2 * sizeof(double));
                    }
                }
            } else {
                if (input[10] <= 40.5) {
                    if (input[9] <= 55296.0) {
                        memcpy(var0, (double[]){0.523238477993129, 0.47676152200687105}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.2365702479338843, 0.7634297520661157}, 2 * sizeof(double));
                    }
                } else {
                    memcpy(var0, (double[]){1.0, 0.0}, 2 * sizeof(double));
                }
            }
        } else {
            if (input[9] <= 165888.0) {
                if (input[8] <= 5.5) {
                    if (input[8] <= 3.5) {
                        memcpy(var0, (double[]){0.35707165109034267, 0.6429283489096573}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.2423355025307303, 0.7576644974692697}, 2 * sizeof(double));
                    }
                } else {
                    if (input[7] <= 4.5) {
                        memcpy(var0, (double[]){0.13545353445637814, 0.8645464655436219}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.10462141609868754, 0.8953785839013124}, 2 * sizeof(double));
                    }
                }
            } else {
                memcpy(var0, (double[]){1.0, 0.0}, 2 * sizeof(double));
            }
        }
    } else {
        if (input[10] <= 4.5) {
            if (input[7] <= 18.5) {
                if (input[7] <= 0.5) {
                    if (input[9] <= 6144.0) {
                        memcpy(var0, (double[]){0.8039637250174141, 0.19603627498258586}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.5159403051133455, 0.4840596948866544}, 2 * sizeof(double));
                    }
                } else {
                    if (input[8] <= 499.5) {
                        memcpy(var0, (double[]){0.9474542331320098, 0.0525457668679902}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.7107461670560206, 0.28925383294397944}, 2 * sizeof(double));
                    }
                }
            } else {
                if (input[7] <= 59.5) {
                    if (input[8] <= 34.5) {
                        memcpy(var0, (double[]){0.8528082463327606, 0.14719175366723933}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.6129184120518043, 0.3870815879481957}, 2 * sizeof(double));
                    }
                } else {
                    if (input[8] <= 9.5) {
                        memcpy(var0, (double[]){0.829654403567447, 0.17034559643255295}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.3816979819067502, 0.6183020180932498}, 2 * sizeof(double));
                    }
                }
            }
        } else {
            if (input[8] <= 4.5) {
                if (input[9] <= 129024.0) {
                    if (input[7] <= 0.5) {
                        memcpy(var0, (double[]){0.2873134328358209, 0.7126865671641791}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.9179992199687987, 0.08200078003120125}, 2 * sizeof(double));
                    }
                } else {
                    if (input[9] <= 151552.0) {
                        memcpy(var0, (double[]){0.5250922509225092, 0.4749077490774908}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.035830618892508145, 0.9641693811074918}, 2 * sizeof(double));
                    }
                }
            } else {
                if (input[9] <= 75776.0) {
                    if (input[7] <= 156.5) {
                        memcpy(var0, (double[]){0.3467022139793671, 0.6532977860206329}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.7718523750662193, 0.22814762493378068}, 2 * sizeof(double));
                    }
                } else {
                    if (input[8] <= 16.5) {
                        memcpy(var0, (double[]){0.12165635839123554, 0.8783436416087644}, 2 * sizeof(double));
                    } else {
                        memcpy(var0, (double[]){0.2281333156612257, 0.7718666843387743}, 2 * sizeof(double));
                    }
                }
            }
        }
    }
    memcpy(output, var0, 2 * sizeof(double));
}
