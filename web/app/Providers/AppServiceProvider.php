<?php

namespace App\Providers;

use App\Models\Account;
use Illuminate\Support\Facades\Gate;
use Illuminate\Support\ServiceProvider;

class AppServiceProvider extends ServiceProvider
{
    /**
     * Register any application services.
     */
    public function register(): void
    {
        //
    }

    /**
     * Bootstrap any application services.
     */
    public function boot(): void
    {
        // An account with admin set in MySQL reads the players' reports.
        Gate::define('admin', fn (Account $account) => $account->admin);
    }
}
