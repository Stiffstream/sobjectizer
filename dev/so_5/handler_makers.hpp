/*
 * SObjectizer-5
 */

/*!
 * \since v.5.5.13
 *
 * \file
 * \brief Various stuff for creation of event handlers.
 */

#if !defined( SO_5_HANDLER_MAKERS_HPP )
#define SO_5_HANDLER_MAKERS_HPP

#include <so_5/exception.hpp>
#include <so_5/ret_code.hpp>

#include <so_5/details/lambda_traits.hpp>
#include <so_5/details/always_false.hpp>

#include <so_5/execution_demand.hpp>
#include <so_5/message_handler_format_detector.hpp>
#include <so_5/mbox.hpp>

#include <so_5/cpp_coro/details/top_level_task.hpp>

#include <algorithm>

#if defined(__clang__) && (__clang_major__ >= 16)
#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Wunsafe-buffer-usage"
#endif

namespace so_5 {

namespace details {

/*!
 * \brief Various helpers for event subscription.
 *
 * \since v.5.3.0
 */
namespace event_subscription_helpers
{

/*!
 * \brief Helper metafunction for detection of so_5::cpp_coro::task_t<void>.
 *
 * Has `true` value if @a Result is so_5::cpp_coro::task_t<void>.
 *
 * \since v.5.8.7
 */
template< typename Result >
constexpr bool does_return_task_of_void_v =
		std::is_same_v< Result, so_5::cpp_coro::task_t<void> >;

/*!
 * \brief Get actual agent pointer.
 *
 * \throw exception_t if dynamic_cast fails.
 */
template< class Agent >
Agent *
get_actual_agent_pointer( agent_t & agent )
{
	// Agent must have right type.
	Agent * cast_result = dynamic_cast< Agent * >( &agent );

	// Was conversion successful?
	if( nullptr == cast_result )
	{
		// No. Actual type of the agent is not convertible to the Agent.
		SO_5_THROW_EXCEPTION(
			rc_agent_incompatible_type_conversion,
			std::string( "Unable convert agent to type: " ) +
				typeid(Agent).name() );
	}

	return cast_result;
}

/*!
 * \brief A helper template for create an argument for event handler
 * in the case when argument is passed as value or const reference.
 *
 * \note Msg can't be a type of a signal.
 *
 * \since v.5.5.14
 */
template< typename Msg >
struct event_handler_arg_maker
{
	using traits_type = message_payload_type< Msg >;

	static void
	ensure_appropriate_type()
	{
		ensure_not_signal< Msg >();
	}

	static const Msg &
	make_arg( message_ref_t & mf )
	{
		auto msg = message_payload_type< Msg >::extract_payload_ptr( mf );

		return *msg;
	}
};

/*!
 * \brief A helper template for create an argument for event handler
 * in the case when argument is passed as message hood.
 * \since v.5.5.14
 */
template< typename Msg >
struct event_handler_arg_maker< mhood_t< Msg > >
{
	using traits_type = message_payload_type< Msg >;

	static void
	ensure_appropriate_type()
	{
	}

	static mhood_t< Msg >
	make_arg( message_ref_t & mf )
	{
		return mhood_t< Msg >{ mf };
	}
};

/*!
 * \brief A helper template for create an argument for event handler
 * in the case when argument is passed as message hood.
 *
 * \since v.5.5.19
 */
template< typename Msg >
struct event_handler_arg_maker< mhood_t< immutable_msg<Msg> > >
{
	using traits_type = message_payload_type< immutable_msg<Msg> >;

	static void
	ensure_appropriate_type()
	{
	}

	static mhood_t< immutable_msg<Msg> >
	make_arg( message_ref_t & mf )
	{
		return { mf };
	}
};

/*!
 * \brief A helper template for create an argument for event handler
 * in the case when argument is passed as message hood.
 *
 * \since v.5.5.19
 */
template< typename Msg >
struct event_handler_arg_maker< mhood_t< mutable_msg<Msg> > >
{
	using traits_type = message_payload_type< mutable_msg< Msg > >;

	static void
	ensure_appropriate_type()
	{
		ensure_not_signal<Msg>();
	}

	static mhood_t< mutable_msg<Msg> >
	make_arg( message_ref_t & mf )
	{
		return { mf };
	}
};

/*
 * Disable usage of mutable_msg<Msg> as parameter of an event handler.
 */
template< typename Msg >
struct event_handler_arg_maker< mutable_msg<Msg> >
{
	using traits_type = message_payload_type< mutable_msg<Msg> >;

	static void
	ensure_appropriate_type()
	{
		static_assert(always_false<Msg>::value,
				"mutable_msg<T> can't be used as type of event handler parameter");
	}

	static mutable_msg<Msg>
	make_arg( message_ref_t & ) { return {}; }
};

/*
 * Disable usage of immutable_msg<Msg> as parameter of an event handler.
 */
template< typename Msg >
struct event_handler_arg_maker< immutable_msg<Msg> >
{
	using traits_type = message_payload_type< immutable_msg<Msg> >;

	static void
	ensure_appropriate_type()
	{
		static_assert(always_false<Msg>::value,
				"immutable_msg<T> can't be used as type of event handler parameter");
	}

	static immutable_msg<Msg>
	make_arg( message_ref_t & ) { return {}; }
};

/*!
 * \brief Helper template for creation of event handler with actual
 * argument.
 *
 * \since v.5.5.14
 */
template< typename Handler_Type, typename Result, typename Arg >
msg_type_and_handler_pair_t
make_handler_with_arg( Handler_Type lambda )
	{
		using arg_maker = event_handler_arg_maker< Arg >;

		arg_maker::ensure_appropriate_type();

		event_handler_holder_t method;

		if constexpr( does_return_task_of_void_v< Result > )
			{
				method = async_event_handler_method_t{
						[lambda]
						(message_ref_t message_ref) mutable
						-> so_5::cpp_coro::task_t< void >
						{
							co_await lambda( arg_maker::make_arg( message_ref ) );
						}
					};
			}
		else
			{
				method = sync_event_handler_method_t{
						[lambda](message_ref_t & message_ref) mutable
						{
							lambda( arg_maker::make_arg( message_ref ) );
						}
					};
			}

		return msg_type_and_handler_pair_t{
				arg_maker::traits_type::subscription_type_index(),
				std::move(method),
				arg_maker::traits_type::mutability() };
	}

/*!
 * \brief A function for creation event handler.
 *
 * \since v.5.6.0
 */
template< class Lambda >
details::msg_type_and_handler_pair_t
make_handler_from_lambda_or_free_function( Lambda && lambda )
	{
		using namespace so_5::details::lambda_traits;
		using namespace so_5::details::event_subscription_helpers;

		using Traits = traits< typename std::decay< Lambda >::type >;
		using Result = typename Traits::result_type;
		using Message = typename Traits::argument_type;
		using Transformed_Lambda = typename Traits::pass_by_type;

		return make_handler_with_arg< Transformed_Lambda, Result, Message >(
				std::forward< Lambda >(lambda) );
	}

/*!
 * \brief The stuff to avoid internal compiler error in GCC 15.2
 *
 * The GCC 15.2 from Ubuntu 26.04.01 crashes on code like this:
 * \code
 * co_await (agent->*pfn)( something );
 * \endcode
 * This code is not a problem for GCC 13.3 or GCC 16.2, but the
 * GCC 15.2 crashes. As a workaround a couple of helpers from
 * this namespace has to be used.
 */
namespace gcc_15_2_workaround
{

template< typename Agent, typename Method_Pointer, typename Arg >
decltype(auto)
wrap_agent_method_call(
	Agent * agent,
	Method_Pointer pfn,
	Arg && arg )
	{
		return (agent->*pfn)( std::forward<Arg>(arg) );
	}

template< typename Agent, typename Method_Pointer >
[[nodiscard]]
so_5::cpp_coro::details::top_level_task_t< void >
make_top_level_task_from_agent_and_method_pointer(
	Agent * agent,
	Method_Pointer pfn,
	message_ref_t msg )
	{
		using pfn_traits = is_agent_method_pointer<
				method_arity::unary,
				Method_Pointer>;

		using arg_maker = event_handler_arg_maker<
				typename so_5::details::lambda_traits::plain_argument_type<
						typename pfn_traits::argument_type>::type >;

		co_await wrap_agent_method_call(
				agent,
				pfn,
				arg_maker::make_arg( msg ) );
	}

} /* namespace gcc_15_2_workaround */

/*!
 * \brief Helper template for creation of event handler with actual
 * argument.
 *
 * \since v.5.5.14
 */
template< typename Agent, typename Method_Pointer >
typename std::enable_if<
		is_agent_method_pointer<
				method_arity::unary,
				Method_Pointer>::value,
		msg_type_and_handler_pair_t >::type
make_handler_with_arg_for_agent(
	Agent * agent,
	Method_Pointer pfn )
	{
		using pfn_traits = is_agent_method_pointer<
				method_arity::unary,
				Method_Pointer>;

		static_assert(
				std::is_same<Agent, typename pfn_traits::agent_type>::value,
				"Agent type must be the same" );

		using arg_maker = event_handler_arg_maker<
				typename so_5::details::lambda_traits::plain_argument_type<
						typename pfn_traits::argument_type>::type >;

		using result_type = typename pfn_traits::result_type;

		arg_maker::ensure_appropriate_type();

		event_handler_holder_t method;

		if constexpr( does_return_task_of_void_v< result_type > )
			{
				using so_5::cpp_coro::details::top_level_task_t;

				method = [agent, pfn](message_ref_t & message_ref)
				{
					using namespace gcc_15_2_workaround;

					agent->so_execute_top_level_task(
							make_top_level_task_from_agent_and_method_pointer(
									agent,
									pfn,
									message_ref ) );
				};
			}
		else
			{
				method = [agent, pfn](message_ref_t & message_ref)
				{
					(agent->*pfn)( arg_maker::make_arg( message_ref ) );
				};
			}

		return msg_type_and_handler_pair_t{
				arg_maker::traits_type::subscription_type_index(),
				method,
				arg_maker::traits_type::mutability() };
	}

/*!
 * \brief Ensure that mutability of message is compatible with
 * mutability of target mbox.
 *
 * \since v.5.5.21
 */
inline void
ensure_handler_can_be_used_with_mbox(
	const ::so_5::details::msg_type_and_handler_pair_t & handler,
	const ::so_5::mbox_t & target_mbox )
{
	if( message_mutability_t::mutable_message == handler.m_mutability &&
			mbox_type_t::multi_producer_multi_consumer == target_mbox->type() )
		SO_5_THROW_EXCEPTION( rc_subscription_to_mutable_msg_from_mpmc_mbox,
				std::string( "subscription to mutable message from MPMC mbox "
						"is disabled, msg_type=" )
				+ handler.m_msg_type.name() );
}

} /* namespace event_subscription_helpers */

} /* namespace details */

//
// preprocess_agent_event_handler
//
/*!
 * \brief Do preprocessing and some verification of event handler
 * and return msg_type_and_handler_pair for it.
 *
 * This overload is intended to be used for pointers to members.
 *
 * \note
 * Throws is handler can't be used with this type of mbox
 * (for example: handler is for mutable message but mbox is
 * Multi-Consumer one).
 *
 * \since v.5.5.21
 */
template< typename Method_Pointer >
typename std::enable_if<
		details::is_agent_method_pointer<
				details::method_arity::unary,
				Method_Pointer>::value,
		details::msg_type_and_handler_pair_t >::type
preprocess_agent_event_handler(
	const mbox_t & mbox,
	agent_t & agent,
	Method_Pointer pfn )
	{
		using namespace details::event_subscription_helpers;

		using agent_type =
				typename details::is_agent_method_pointer<
						details::method_arity::unary, Method_Pointer>::agent_type;

		// Agent must have right type.
		auto cast_result = get_actual_agent_pointer< agent_type >( agent );

		const auto ev = make_handler_with_arg_for_agent( cast_result, pfn );

		ensure_handler_can_be_used_with_mbox( ev, mbox );

		return ev;
	}

//
// preprocess_agent_event_handler
//
/*!
 * \brief Do preprocessing and some verification of event handler
 * and return msg_type_and_handler_pair for it.
 *
 * This overload is intended to be used for lambdas or functional objects.
 *
 * \attention
 * Only lambda functions or functional objects in the following format
 * are supported:
 * \code
 * ret_type (message_type);
 * ret_type (const message_type &);
 * ret_type (mhood_t<message_type>);
 * \endcode
 *
 * \since v.5.5.21
 */
template< typename Agent, typename Lambda >
typename std::enable_if<
		details::lambda_traits::is_lambda<Lambda>::value,
		details::msg_type_and_handler_pair_t >::type
preprocess_agent_event_handler(
	const mbox_t & mbox,
	Agent & agent,
	Lambda && lambda )
	{
		using namespace details::event_subscription_helpers;

		auto ev = make_handler_from_lambda_or_free_function(
				std::forward<Lambda>(lambda) );

		// If async_handler is specified then it has to be wrapped
		// into special sync_handler.
		if( auto * async = std::get_if<async_event_handler_method_t>(
				std::addressof(ev.m_handler) ) )
			{
				ev.m_handler =
						[agent_ptr = std::addressof(agent),
						h = std::move(*async)]
						( message_ref_t & msg )
						{
							using so_5::cpp_coro::details::top_level_task_t;

							const auto task =
								[]( async_event_handler_method_t hld, message_ref_t msg )
								-> top_level_task_t< void >
							{
								co_return co_await hld( msg );
							};

							agent_ptr->so_execute_top_level_task( task( h, msg ) );
						};
			}

		ensure_handler_can_be_used_with_mbox( ev, mbox );

		return ev;
	}

namespace details {

/*!
 * \brief The result of an attempt to find and call handler for
 * a message.
 *
 * \since v.5.8.7
 */
enum class find_then_call_result_t
	{
		//! No handlers found.
		not_found,
		//! Appropriate handler found and invoked.
		found_and_called
	};

//
// handlers_bunch_basics_t
//
/*!
 * \brief Basic part of handlers_bunch implementation.
 *
 * \note This part is not depends on template parameters.
 * \since v.5.5.13
 */
struct handlers_bunch_basics_t
	{
		/*!
		 * \brief Preparation of message handlers vector.
		 *
		 * Message handlers vector must be ordered by msg_type.
		 * And must not contain two or more handlers for the same msg_type.
		 *
		 * Vector to be processed is defined by range [left, right).
		 *
		 * \throw so_5::exception_t if there are several handlers for
		 * the same message type.
		 */
		static inline void
		prepare_handlers(
			msg_type_and_handler_pair_t * left,
			msg_type_and_handler_pair_t * right )
			{
				std::sort( left, right );
				auto duplicate = std::adjacent_find( left, right );
				if( duplicate != right )
					SO_5_THROW_EXCEPTION( rc_several_handlers_for_one_message_type,
							std::string( "several handlers are defined for message; "
									"msg_type: " ) + duplicate->m_msg_type.name() );
			}

		/*!
		 * \brief Find and exec message handler.
		 *
		 * Message handlers vector to be used in handling of message
		 * is defined by range [left, right).
		 *
		 * \note The message handler vector [left, right) must be previously
		 * prepared by prepare_handlers().
		 */
		SO_5_FUNC static
		find_then_call_result_t
		find_and_use_handler(
			const msg_type_and_handler_pair_t * left,
			const msg_type_and_handler_pair_t * right,
			const std::type_index & msg_type,
			message_ref_t & message );

		/*!
		 * \brief Find and exec asynchronous message handler.
		 *
		 * Message handlers vector to be used in handling of message
		 * is defined by range [left, right).
		 *
		 * \note The message handler vector [left, right) must be previously
		 * prepared by prepare_handlers().
		 *
		 * \since v.5.8.7
		 */
		SO_5_FUNC static
		so_5::cpp_coro::task_t< find_then_call_result_t >
		find_and_use_handler_async(
			const msg_type_and_handler_pair_t * left,
			const msg_type_and_handler_pair_t * right,
			std::type_index msg_type,
			message_ref_t message );
	};

//
// handlers_bunch
//
/*!
 * \brief Template class for storing bunch of message handlers.
 * \since v.5.5.13
 */
template< std::size_t N >
class handlers_bunch_t : private handlers_bunch_basics_t
	{
		//! Vector of message handlers.
		/*!
		 * Will be ordered by msg_type after invoking prepare() method.
		 */
		msg_type_and_handler_pair_t m_handlers[ N ];

	public :
		handlers_bunch_t()
			{}

		//! Add another handler to the specified index.
		void
		add_handler(
			//! Index for new handler.
			std::size_t index,
			//! Message handler to be added.
			msg_type_and_handler_pair_t && handler )
			{
				m_handlers[ index ] = std::move(handler);
			}

		//! Prepare bunch to use with actual messages.
		/*!
		 * \note This method must be called only after all handlers are
		 * stored in m_handlers vector.
		 */
		void
		prepare()
			{
				prepare_handlers( m_handlers, m_handlers + N );
			}

		//! Find handler for a message and execute it.
		[[nodiscard]]
		find_then_call_result_t
		handle(
			//! Type of a message or signal.
			const std::type_index & msg_type,
			//! Message instance to be processed.
			message_ref_t & message ) const
			{
				return find_and_use_handler(
						m_handlers, m_handlers + N,
						msg_type,
						message );
			}

		//! Find a handler for a message and execute it asynchronously.
		/*!
		 * \since v.5.8.7
		 */
		so_5::cpp_coro::task_t< find_then_call_result_t >
		handle_async(
			//! Type of a message or signal.
			std::type_index msg_type,
			//! Message instance to be processed.
			message_ref_t message ) const
			{
				return find_and_use_handler_async(
						m_handlers, m_handlers + N,
						msg_type,
						std::move(message) );
			}
	};

/*!
 * \brief A specialization of handlers_bunch_t for the case when there
 * is no any handlers.
 * \since v.5.5.13
 */
template<>
class handlers_bunch_t< 0 >
	{
	public :
		handlers_bunch_t()
			{}

		void
		prepare()
			{
				/* NOTHING TO DO! */
			}

		find_then_call_result_t
		handle(
			const std::type_index & /*msg_type*/,
			message_ref_t & /*message*/ ) const
			{
				return find_then_call_result_t::not_found;
			}

		so_5::cpp_coro::task_t< find_then_call_result_t >
		handle_async(
			const std::type_index & /*msg_type*/,
			message_ref_t /*message*/ ) const
			{
				co_return find_then_call_result_t::not_found;
			}
	};

//
// fill_handlers_bunch
//

template< typename Bunch >
void
fill_handlers_bunch( Bunch & bunch, std::size_t )
	{
		bunch.prepare();
	}

template< typename Bunch, typename... Others >
void
fill_handlers_bunch(
	//! What to fill.
	Bunch & bunch,
	//! An index for next handler.
	std::size_t index,
	//! Next handler to be inserted.
	msg_type_and_handler_pair_t && handler,
	//! All other handlers.
	Others &&... other_handlers )
	{
		bunch.add_handler( index, std::move(handler) );
		fill_handlers_bunch( bunch, index + 1,
				std::forward< Others >(other_handlers)... );
	}

template< typename Bunch, typename Lambda, typename... Others >
void
fill_handlers_bunch(
	//! What to fill.
	Bunch & bunch,
	//! An index for next handler.
	std::size_t index,
	//! Next handler to be inserted.
	Lambda && lambda,
	//! All other handlers.
	Others &&... other_handlers )
	{
		using namespace event_subscription_helpers;

		bunch.add_handler( index,
				make_handler_from_lambda_or_free_function(
						std::forward<Lambda>( lambda ) ) );

		fill_handlers_bunch( bunch, index + 1,
				std::forward< Others >(other_handlers)... );
	}

} /* namespace details */

} /* namespace so_5 */

#if defined(__clang__) && (__clang_major__ >= 16)
#pragma clang diagnostic pop
#endif

#endif

